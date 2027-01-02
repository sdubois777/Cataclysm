  

  
  

**CATACLYSM**

Game Design Document

*An ARPG Dungeon Crawler with Empire Management and Roguelike Systems*

**This file is the design. Edit it directly.** It is the authoritative copy and has been since 2026-08-02; the Google Drive original it was exported from is historical and is not synced back.

**There is no version number, deliberately.** This file used to carry "Version 0.3" while its filename said `_v2` and the Drive document was titled `Cataclysm_GDD_v2(1)` — three identifiers for one document, none of which was ever advanced when the design changed. The version of this document is its git history: every change arrives through a pull request, and `docs/DECISIONS.md` records the reasoning behind each one. A hand-maintained number would be a fourth thing to keep in step with the other three. The `_v2` in the filename is part of the name inherited from Drive and is not a counter.

**There is no table of contents.** The exported one was 106 links back into the Google Drive document, all pointing at the same anchor, and it went stale the moment a heading changed. GitHub builds an outline from the headings below.

# **I. Executive Summary**

Cataclysm is a dark fantasy ARPG dungeon crawler fused with real-time empire management and roguelike progression. The player defends a crumbling empire against up to eight simultaneous supernatural Cataclysms, each relentlessly spawning dungeons to destroy player cities. The core tension is time — every action costs days, dungeons resolve on timers, and the Cataclysm marches toward the capital whether the player is ready or not.

  

Between dungeon runs, players manage a layered empire of Outposts, Bulwarks, and Sanctuaries ringed around a central Pillar, making strategic decisions about which cities to defend, when to sacrifice resources, and how to spend limited upgrade slots. Character power comes from a deep itemization system — weapon type and damage type determine available skills, passive class trees unlock unique identities and resources, and enchantments provide high-variance build-defining modifiers.

  

The game is won by defeating the Cataclysm boss dungeon. It is lost when the Pillar is lost: a clear path to the capital opening does not end the run, it starts the Last Stand, in which the boss dungeon moves to the Pillar and the player fights it there. (This sentence said the run "is lost when a clear path to the capital is opened" until 2026-11-02; the project owner ruled that wrong on 2026-09-06, verbatim "Losing the Pillar ends the run (Recommended)", issue #1324.) Each run that fails feeds permanent empire-wide upgrades, making each attempt stronger than the last in a true roguelike loop.

  

|  |  |
| :-: | :-: |
| **KEY PILLARS** | Time is the primary resource. Decisions cascade. Power comes from itemization, not character levels alone. Every run is winnable — and every failure teaches something. |

  

# **II. Game Concept**

## **Genre and Setting**

Cataclysm is a top-down real-time action RPG set in a dark fantasy world on the brink of annihilation. The tone is grim and urgent — ancient evils stir, empires crumble, and only the player stands between civilization and oblivion. The visual and tonal direction draws from high-fantasy medieval warfare fused with eldritch cosmic horror.

  

## **Core Design Pillars**

  - Time is the primary resource — every dungeon, craft, and upgrade costs days. Players must manage their time budget against constantly resolving threats.
  - Build depth through itemization — weapon type determines which skills are available, damage type determines which passive class trees unlock, and enchantments dramatically alter how skills function.
  - Empire under siege — the player is never safe. The Cataclysm actively works to destroy the empire while the player is in dungeons, requiring constant strategic prioritization.
  - Meaningful permanent progression — each run contributes to a meta-progression empire upgrade tree, ensuring no run is wasted.
  - Eight distinct threats — each Cataclysm has a unique world mechanic that fundamentally changes the strategic layer of the game.

  

# **III. Story and Lore**

In the annals of time, an ominous force has lingered — an Ancient Evil, a malevolence veiled in the enigma of its origins. Stirring once every century, this sinister specter manifests in cataclysmic upheavals, unleashing arcane dungeons upon the realm of humanity. Within these labyrinthine depths, malevolent entities emerge, their nefarious intent focused on the unraveling of all that is dear to mankind.

  

Eight times has this cyclical malevolence gripped the world, each iteration carrying a unique harbinger of dread: Demons, Death, War, Famine, Pestilence, Celestial, Chaos, and Void. These cataclysms, etched into history's pages, strike fear into the hearts of those who recount the tales. With each surge, they challenge the resilience of civilizations teetering on the precipice of destruction.

  

As the Ancient Evil awakens, a resounding call echoes across time, summoning forth champions from the diverse tapestry of fate. These heroes bear lineages as diverse as the landscapes they traverse — icy peaks, scorching deserts, and all between. Their collective purpose: to stand against the encroaching darkness and to defy the malevolent forces threatening to plunge the world into eternal night.

  

Amidst the dungeons' perilous challenges, heroes unearth not only artifacts but the complexities of their own existence. Choices made within the dungeons echo through the corridors of time, creating a tapestry of personal struggles, redemption arcs, and sacrifices. The tale of cataclysms, heroes, and Ancient Evil beckons the brave to inscribe their legacy upon the pages of history.

  

# **IV. Gameplay Mechanics**

## **Character Creation and Customization**

When starting a new character, players choose a starting weapon type and damage type, which determines their initial skill set and first available passive class tree.

**How the character looks is set with sliders and lists:** man or woman; sliders for
height, weight and muscle; a hairstyle from a list of many; and a hair colour, a skin
tone and an eye colour. Every piece of armor follows the body the sliders make,
and covers the skin under it at every face and at every mix of weight and muscle. Looks
change nothing a character can do: height does not change reach, speed, or where a hit
lands. The creator stays short, because build identity comes from gear and passives,
not appearance.

**Thirteen of the fourteen weapon types may be chosen.** The Shield may not. It
is a one-handed weapon and a single one-handed weapon is a legal loadout, so a
character created holding only a Shield would be legal — and unable to hurt
anything, because the Shield grants no attack damage and every skill's damage is
a percentage of weapon damage. Nothing else about the Shield changes: a character
may still pick one up and hold it in the second hand, which is what it is for.

**A damage type with no skills written for the chosen weapon is not offered.** Many
pairings of weapon type and damage type have none yet, and a character made from
one would have only its basic attack, so the creator leaves that damage type off
its list until the skills are written. A damage type the weapon can never carry is
listed and cannot be chosen. A character saved with a pairing that is not offered
still loads with it.

**The choices of looks stand on the right of the same screen**, and the character stands in
its middle and changes while a slider is dragged: sixteen faces for men and thirteen for
women, each chosen from its small picture, eight skin tones, eight eye colors, twelve hair colors, hairstyles, and for men a
beard or none. The character can be turned with the mouse and seen from near.

**A character that exists can change its look at any time, free of charge**, with "Change
look" beside its name in the list of characters, in the middle of a run too. A change of
look changes nothing else of the character.

  

### **Difficulty Options**

**There are two independent choices, not one list.** A character has exactly one
lethality mode, and separately may set the Solo Self-Found flag. Hardcore Solo
Self-Found and Heretic Solo Self-Found are both real combinations.

**Lethality mode. Choose one.**

| Mode | Dying costs | Equipment lost on death | Heads-up display | Other |
| :-: | :-: | :-: | :-: | :-: |
| Standard | 5 days | none | shown | — |
| Hardcore | 10 days | each of the 18 equipped pieces drops with a 10% chance, so 1.8 on average | map overlay only | — |
| Heretic | 15 days | each equipped piece drops with a 20% chance, and at least 2 always drop, so 3.7 on average | hidden | Surges spawn 25% more dungeons, rounded down: 30 where a Surge brings 24, which is also the most one Surge may bring. Cities have 2 upgrade slots instead of 3. |

**Solo Self-Found. Optional. Combines with any lethality mode.**

| Flag | Rules |
| :-: | :-: |
| Solo Self-Found (SSF) | No auction house, and no shared stash: it opens a private stash of its own instead, the same 600 slots, shared with nobody. Drop rates are unchanged. |

**Both choices are locked at character creation and cannot be changed
afterwards.** The lethality mode never changes, in either direction, and dying
does not change it — a Hardcore or Heretic character that dies stays Hardcore or
Heretic and pays the day cost in the table above. The Solo Self-Found flag never
comes off, so a Solo Self-Found character can never use the auction house or the
shared stash. A player who wants a different combination makes a new character.
This is what makes a mode worth anything: a Heretic Solo Self-Found character
carried those rules for its whole life, and could not have switched them off at
the moment they became inconvenient.



**Nor can a fight be switched off at the moment it becomes inconvenient.** The
game saves itself constantly and there is no manual save, so closing the game
part way through a losing boss fight does not undo it: the character comes back
at the health it had, in front of a boss at the health it had. The fight resumes
from a still moment rather than mid-blow, so what quitting buys is a breather
and not a reset. `Save_System_Design.md` section 6 states exactly what is
restored, what is not, and the one thing this cannot prevent: an **offline**
save file can be copied and put back, so an offline Hardcore character is on its
honour and the game should say so rather than implying a guarantee it does not
have.

**Each lethality mode has its own empire upgrade tree.** A character's empire
meta-progression is shared with every other character in the same mode and with
no character in another one, so choosing Hardcore or Heretic for the first time
means starting that mode's tree from nothing. This is the largest cost of the
choice and it is permanent, because the mode cannot be changed afterwards.

**Solo Self-Found is stricter than that, and it is the harsher of the two
choices.** A Solo Self-Found character has its own empire upgrade tree shared
with no other character at all — not with the others in its lethality mode, and
not with another Solo Self-Found character. So it starts the meta-progression
from nothing, and a second Solo Self-Found character starts from nothing again.
The Empire-Wide Upgrades section states both rules in full.

**The shared stash and the auction house are partitioned the same way.** Standard
characters share one stash and one market, Hardcore characters share a second
pair, and Heretic characters share a third. Nothing moves between them. This
exists for the same reason the tree partition does: a fully geared handoff from a
mature Standard character is a larger head start for a first Heretic character
than any number of empire upgrade points, so sealing the tree alone would close
the smaller route and leave the larger one open. A Solo Self-Found character is
unaffected, because it has neither.

**Offline and online are a second partition, crossing the first.** A character is
created as either offline or online and never changes, in either direction.
Those two populations share nothing at all: an offline character and an online
character never share an empire upgrade tree, a stash, a market or a balance of
gold, even when both are Standard. So the partition key is the population
together with the lethality mode, and a player who plays both holds up to six of
everything the account shares rather than three.

**That is forced by the rule that separated the populations, not added to it.**
An offline save is a local file and a local file can be edited, which is why
offline characters have no auction house and no ladder and never exchange
snapshots with the shared table of corrupted characters. A stash that both an
offline and an online character could open would be a route straight through
that rule: an item edited into a local save, placed in the stash, and withdrawn
by an online character reaches the auction house and the ladder. Sealing the
market against offline characters and leaving a shared container open beside it
would close the smaller route and leave the larger one open, which is the same
mistake the lethality mode partition above exists to avoid.

**No mode grants increased loot.** Drop rate belongs to the difficulty tier,
which is the axis this game already scales content on. That is where every
shipped game in the genre puts it: Path of Exile's Solo Self-Found league has
drop rates identical to trade, and Diablo IV attaches drops to the World Tier
rather than to the Hardcore flag. A player choosing a harder mode is buying the
challenge, not a reward multiplier. `docs/DECISIONS.md` records the sources.

  

## **Controls and Key Bindings**

The following are default controls. Players with multiple damage types can map multiple abilities of the same type to available slots.

  

**The basic attack is on the left mouse button.** It fires when the player clicks an enemy that is within its reach, and keeps firing at the weapon's attack speed while the button is held on one. A ranged weapon's shots do not hold the next one back, however far they fly: the stated attack speed is what the player gets. Clicking an enemy that is further away walks the character into reach and then swings. A player who is steering with the movement keys or holding Left Shift is not walked: the press attacks toward the cursor from where they stand, as the same press on open ground does. Nor is a player who cannot walk but can fight, one who is pinned or whom Fortify or Fortress roots: the press attacks toward that enemy from where they stand, and the walk begins once they may walk. When the enemy an attack is held on dies, the held button goes on attacking toward the cursor under keyboard movement or with Left Shift held, and stops under mouse movement without it. It used to fire by itself whenever any creature was near; the project owner reversed that on 2026-09-02 after playing it.

  

**A click does not have to be exactly on an enemy.** A press within a metre of an enemy's body, along the floor, is a press on that enemy, and between two it is the nearer. When the cursor is beside the enemy and not on it, the name of a dropped item or of a floor object under the cursor is taken first, so an item beside a creature can still be picked up. **And a press on open ground can attack:** under keyboard movement it attacks toward the cursor, and under mouse movement it does so while Left Shift is held and is a walk otherwise. Holding the button keeps attacking toward wherever the cursor then points. Opening a menu screen or pausing the game ends an attack being held, on an enemy or on open ground. The next press starts a new one, and so does a button still held down when a paused game runs again. Both are the same for every weapon. With the basic attack converted into a skill gadget or trap, only a press on an enemy places one. This answers the project owner's play test of 2026-11-26, "it's too strict with where the mouse cursor has to be, so you can't really run and gun because it just doesn't fire" (issue #2949).

  

**Every ability aims at the cursor, never the way the character is walking.** The project owner, 2026-11-23: "It should be towards the cursor." A basic attack clicked on an enemy is aimed at that enemy. An ability on a key is aimed at the point under the cursor, and when the cursor is on an enemy, at that enemy rather than at the floor seen behind its body. Only when the cursor points at nothing in the world, past the floor's edge, does an ability go the way the character faces.

  

**There are two schemes and only one is active at a time.** They differ in what moves the character. The Support ability and directional movement both want W, and one key cannot be both, so each scheme gives W to one of them. Keyboard movement ships as the default. The scheme is chosen by `DefaultMappingContext` in `game/Config/DefaultGame.ini`; there is no in-game setting for it yet, which needs the interface work in the Core Interface Screens section.

  

### **Scheme 1: mouse movement**

| Input | Action |
| :-: | :-: |
| LMB | Attack the enemy under or beside the cursor, pick up the dropped item under the cursor, or move to the point clicked. Which one is decided by what is under the cursor. With Left Shift held, a press on open ground attacks toward the cursor instead of moving. On a skill box of the bar it opens the skill choice screen with that key selected, and is neither an attack nor a move (issue #837, ruled 2026-11-24); "K: skills" is written by the bar. |
| Left Shift | Held: stand still. Abilities fire without the character moving. |
| RMB | Heavy ability |
| Q | Special ability |
| W | Support ability |
| E | Aura ability (toggle) |
| R | Ultimate ability |
| Spacebar | Movement ability |
| Mouse wheel | Camera distance |
| Left stick | Directional movement |
| I | Open and close the carried inventory |
| C | Open and close the character sheet: every stat the character has, and the attributes to spend points into |
| P | Open and close the passive class tree |
| K | Open and close the skill choice screen: which skill from the pool goes on which key |
| M | Open and close the empire map: every city, what is standing on it, and how long until the next wave |
| Tab | Show and hide the map of the current floor, drawn over play: where you have been, and the stairs once seen |
| Left Alt | Held: show the drops the loot filter hides, faintly, so they can be clicked |
| L | Open and close the loot filter screen: choose the filter in use, and make, copy, rename, delete and edit your own |
| 2 | Drink the potion in slot 1 |
| 3 | Drink the potion in slot 2 |
| 4 | Drink the potion in slot 3 |
| 5 | Drink the potion in slot 4 |

  

### **Scheme 2: keyboard movement (default)**

WASD moves the character, so the Support ability moves off W to 1. The left mouse button keeps its other two jobs and loses the move order: it attacks and picks things up. Every other binding is the same as scheme 1.

  

| Input | Action |
| :-: | :-: |
| WASD | Directional movement |
| LMB | Attack the enemy under or beside the cursor, pick up the dropped item under the cursor, or attack toward the cursor on open ground. It does not move the character; the keys do that. On a skill box of the bar it opens the skill choice screen with that key selected, and is neither an attack nor a move (issue #837, ruled 2026-11-24); "K: skills" is written by the bar. |
| Left Shift | Held: stand still. Abilities fire without the character moving. |
| RMB | Heavy ability |
| Q | Special ability |
| 1 | Support ability |
| E | Aura ability (toggle) |
| R | Ultimate ability |
| Spacebar | Movement ability |
| Mouse wheel | Camera distance |
| Left stick | Directional movement |
| I | Open and close the carried inventory |
| C | Open and close the character sheet: every stat the character has, and the attributes to spend points into |
| P | Open and close the passive class tree |
| K | Open and close the skill choice screen: which skill from the pool goes on which key |
| M | Open and close the empire map: every city, what is standing on it, and how long until the next wave |
| Tab | Show and hide the map of the current floor, drawn over play: where you have been, and the stairs once seen |
| Left Alt | Held: show the drops the loot filter hides, faintly, so they can be clicked |
| L | Open and close the loot filter screen: choose the filter in use, and make, copy, rename, delete and edit your own |
| 2 | Drink the potion in slot 1 |
| 3 | Drink the potion in slot 2 |
| 4 | Drink the potion in slot 3 |
| 5 | Drink the potion in slot 4 |

  

**Gamepad support is partial.** The left stick moves the character in both schemes. The seven ability slots are not bound to a gamepad yet.

  

### **Pausing**

**The game can always be paused, offline and online.** The project owner, 2026-11-24: "Offline and online, pause is a must". Offline is built; online play is not built, and the rule for it is below.

**Esc closes what is open first, and only Esc with nothing open pauses.** It is the same in both control schemes, and it is not in the two tables above, which list the bindings `tools/generate_input_assets.py` makes: Esc is read by the player controller itself, so that it reaches the game while the game is paused.

- **A screen open:** Esc closes every open screen -- the inventory, the character sheet, the passive tree, the skill choice screen, the loot filter screen, the empire map, a city, the empire upgrade tree, the forge and the merchant -- and the floor object's choice panel, which it closes as its leave button does, choosing nothing. It does not put the pause screen up. In a dungeon the menu screens held the pause (below), so with them closed the game runs. The floor map on Tab is not a screen; it stays.
- **Nothing open:** Esc pauses the game and shows the pause screen: "Paused", a Resume button, and "Esc resumes as well". Under them are the settings of this machine: the Interface size, and since 2026-12-21 the Master, Combat and Voices volumes, 0% to 100% in steps of 10.
- **The pause screen up:** Esc, or Resume, takes it down and lets the game run again -- unless a menu screen is still open in a dungeon, which keeps the game paused until it closes. Esc decides by whether the pause screen is up, not by whether the game is paused, so in a dungeon Esc on an open inventory closes the inventory rather than "resuming" a game the inventory holds.

**Everything in play stops while paused**, because the pause is the engine's own: the world stops ticking its actors and its timers, and its clock stands still. Combat, creature brains, cooldowns, damage over time, ground zones, projectiles, buffs and debuffs, and every dungeon timer (The Reaper's ten seconds, the floor's clocks) stop together, and go on from where they were. Nothing in play runs on the real clock. The player's own frame takes nothing while paused: no material is swept up and no attack is swung. The interface does not pause, so the pause screen works.

**The empire does not run in real time, so there is nothing more to stop there.** Days pass only by what the player does: a floor walked, a death, a craft at the forge, a respec. On the empire map Esc closes the map, and a second Esc pauses as anywhere else.

**A pause is never saved.** The game saves itself on a clock and on events (Save System Design, section 6). The clock stops with the game, and play, which raises the events, has stopped too, so the game writes nothing during a pause (a console command that changes the character still writes it, as it is); nothing a record holds says whether the game was paused, and a game loaded or continued always starts running. Quitting from a pause keeps what the last save held, as quitting at any other moment does.

**In a dungeon, a menu screen pauses the game.** The project owner, 2026-12-06: "any menu screen such as inventory/character screens should also pause the game when in a dungeon." While any of eleven screens is open in a dungeon -- the inventory, the character sheet, the character creator, the passive tree, the skill choice screen, the loot filter screen, the empire map, a city, the empire upgrade tree, the forge and the merchant -- the game is paused as the pause screen pauses it, with no pause screen shown; closing the last one lets it run. This replaces the earlier rule that no screen but the pause screen pauses (the skill choice screen's Q2, 2026-10-25), and takes the shape Path of Exile has had since 3.26, which pauses on its menu and its full-screen interfaces such as the passive tree. Swapping a skill while paused is still safe: a skill's running cooldown moves with it (Q3a).

- **Not paused by:** the floor map on Tab, which is drawn over play and takes no input; the heads-up display's panels (the floor's modifiers, a boss's bar, tooltips, the skill bar); and the floor object's choice panel, which is a choice made in the world, not a menu, so creatures go on while the player decides (ruled by the coordinating session, 2026-12-06, and put to the owner).
- **Outside a dungeon** a screen pauses nothing, because nothing there runs in real time (above).
- **One rule sets the pause.** The game is paused while the pause screen is up, while a walk resumed from a save is held for the first press, or while a menu screen is open in a dungeon, and runs when none of these holds. It is checked every frame, so a screen closed by any route -- its own Close button, Esc, a walk starting, a console command -- lets the game run. Typing `pause` or `Cataclysm.PauseGame` does what Esc does with nothing open: it puts the pause screen up, or takes it down.

**In Play In Editor, Shift+Esc stops Play.** The editor binds Esc to its Stop command and reads it before the game, so `game/Config/DefaultEditorSettings.ini` moves Stop to Shift+Esc for this project. `Cataclysm.PauseGame` pauses and resumes from the console as well.

**Online, when it exists.** The party's rule is the owner's ruling of 2026-11-24; how long a paused instance is held, and boss fights, are recommendations.

- **Solo online: Esc pauses the instance, as offline does.** The instance is the player's alone and the empire clock is moved only by what the player does, so stopping the instance stops everything the player can lose. The server holds a paused instance for a time and then saves and closes it, as Diablo III's solo game is reported by its players to unpause itself and log an idle player out "after a while"; the length is a judgement for the owner. Diablo IV and Last Epoch online cannot pause at all, even alone, and Diablo IV's players go to town to stop; the owner's rule rules that out here.
- **A party: only the host can pause, and the host's pause stops the game for the whole party.** The owner's ruling, 2026-11-24: "Host pauses everyone". A player who is not the host cannot pause the party. Considered and not chosen: the instance pausing only while every player in it has paused, which is how Path of Exile 2's party pause is reported to work (a player's account of an interview with its director; Grinding Gear Games has not published it), and no pause in a party at all.
- **Menu screens (PROPOSED, NOT RULED):** solo online, a menu screen pauses the instance as offline does; in a party no menu screen pauses anyone, the host's included, and only the host's Esc pause stops the party, so the host checking the inventory does not stop four other players. A judgement; no genre source was found for it. Proposed by the session that built issue #3204 and put to the owner on 2026-12-06. Nothing online is built: a client has no game mode to ask, so its screens pause nothing.
- **Boss fights:** Path of Exile refuses to pause during its pinnacle boss fights ("Temporal Interference"). The save design's section 6 asks every way out of a fight to answer its rule, and a pause is not a way out, so nothing here refuses one; if the owner wants such fights unpausable, it is a per-fight flag, and a separate decision.

`docs/DECISIONS.md`, 2026-11-24, has the sources.

  

## **Core Gameplay Loop**

### **Game Start**

**A character's first Cataclysm is selected when the character is created, and it stays selected.** A new character begins against one randomly selected Cataclysm — the selection is made once, at character creation, not afresh at the start of each run. Every time a Cataclysm is defeated, the next run adds one more — so the player will eventually face all eight simultaneously. The run ends when the player defeats the Cataclysm boss dungeon or loses the capital. For now only the Cataclysms that are built — Demonic, Death, War and The Void — are drawn while a tier needs no more than those: a character's first four are those four in a random order, and a tier that needs a fifth adds the unbuilt ones after them, also in a random order (project owner, 2026-11-26). The Void joined them on 2026-12-22; its dungeons hold its own Rift Duelists and Voidlings beside Demonic creatures, dealing Void damage. War was counted as built when this was first written and was taken out the same day, the owner play-testing: "it put me in the war cataclysm, which as far as i'm aware is not built yet"; on 2026-12-03 the owner, asked whether War should count as built now, chose "Count War as built now". A War dungeon is filled with War's own creatures, in squads led by a Centurion (`docs/Proposal_War_Creatures.md`; placed since 2026-12-12), dealing War damage. A run saved before a Cataclysm joined the list keeps the Cataclysms it was saved with, and so does the run after it: a loss replays them, and a win adds the first of the character's order on the new list that the won run did not face.

  

**A failed run replays the same tier against the same Cataclysms.** Failing takes
one of two forms and both count: losing in the Cataclysm boss dungeon, or losing
the Last Stand. Either way the player restarts that run, and the Cataclysms they
face are unchanged. A character at difficulty tier 3 facing Demonic, War and
Death who fails restarts against Demonic, War and Death. Nothing is re-drawn,
because the draw belongs to the character rather than to the attempt. Settled
with the project owner on 2026-09-06. What else a failed run costs, and what it
does not, is set out under Ending a Run later in this section.

  

**So the variety is between characters and the consistency is within one
character's attempts.** Those are the two halves of the same rule and they do not
compete: a player who fails can retry the same opponents and learn them, and a
player who starts a new character gets a different problem. A design where the
draw changed on every attempt would be a different game — retrying would be a
fresh problem each time rather than a second attempt at the same one.

  

**The order the Cataclysms are added in is randomised for each new character.**
Every time a player starts a new character, the order in which Cataclysms are
added per tier is drawn again. There is no Cataclysm that is always first and
none that is always last: **Void is not necessarily the last one added**, and
neither is any other. Settled with the project owner on 2026-09-06.

  

**Why it is randomised: variety, and so that the opening cannot be solved.** A
fixed order would have one best first Cataclysm, one best second, and a
speed-running route that a player learns once and then repeats for every
character afterwards. Drawing the order per character means some Cataclysms are
hard to start with, some combine early into a genuinely difficult run, and a
character may draw a cakewalk for its first four tiers. Which of those a player
gets is part of what makes a character worth starting.

  

**What the rule does not fix.** It says the order is drawn per character and no
more. It does not say whether every ordering is equally likely, nor whether any
pairing is constrained — the reasoning above allows a hard combination early
rather than requiring one. `docs/DECISIONS.md` lists the parts that are
undecided, and issue #1338 carries them.

  

**One question it left open has since been answered.** Whether the drawn order
was held for the character's whole life or drawn again for each run was
unreconciled when this rule was written down; the project owner settled it the
same day, in favour of holding it, which is the first two paragraphs of this
section.

  

**The active Cataclysm determines the player's damage type.** Loot is biased toward weapons tuned to the Cataclysm being fought, and because weapon damage type determines both the available skills and the available class trees, this is what shapes the build a run produces. Fighting the Demonic Cataclysm means mostly Demonic weapons drop, which unlocks the Demonic classes.

  

This is the loop the run is built around: the threat chosen at run start decides what the player can become by the end of it. With several Cataclysms active at once, drops are biased across all of them, which is how a player accumulates the multiple damage types that make multiclassing possible.

  

### **The Surge**

A Surge is triggered at run start and recurs after a fixed number of days or when a city falls. Every Surge brings 24 dungeons, the first one at run start too, and the next comes 90 days after the last. **No Surge brings more than 30 new dungeons**, whatever asked for more, and nothing hits harder for what is cut off. The project owner set the 24 on 2027-01-01 together with the short dungeons ("Dungeon Basics" in section VIII): three times as many dungeons of about a third of the floors. From 2026-10-16 until then the first Surge brought 12 and every later one 8. From 2026-10-13 to 2026-10-16 every Surge brought 5, and until 2026-10-13 4 every 120 days. Every measured figure in this document that is dated before 2026-10-13 was taken under the old rules: a dungeon that resolved stayed on the map, a Quest dungeon's timer cost its city nothing, and a surge came every 120 days at the size each passage states; and a figure dated before 2026-10-16 was taken with waves of 5 and an ordinary dungeon's hit 2.04 times today's, one dated between then and 2027-01-01 with waves of 8, long dungeons and a hit 1.43 times today's (each of the two changes took 0.7 of the hit before it). None of them was measured again. During a Surge, the Cataclysm releases a wave of dungeons that assault random player cities. Players must prioritize which dungeons to tackle before they resolve and which cities to sacrifice.

**A Surge also comes at once when no ordinary dungeon is left on the board**, and it asks for 12 more dungeons than the scheduled one, which the limit of 30 new dungeons cuts to 30, at Heretic as well. The scheduled Surge keeps its own clock, which restarts from the early one, so whichever comes first fires. Only an ordinary dungeon keeps the board from being empty: a Quest dungeon, the Cataclysm boss dungeon and a Fallen City dungeon do not, because none of them ever leaves the map on its own. No minimum gap holds the early Surge back: every Surge adds ordinary dungeons, so the board is not empty again until the player has cleared or lost all of them. The cap the escalation grows to, 42, and the lethality mode's extra dungeons apply after the 12, and the limit of 30 last of all. (It was 4 more, 12 instead of 8, until 2027-01-01.) The project owner ruled the rule on 2026-09-07, verbatim "Anytime there are no longer dungeons on the board, a surge happens"; on 2026-11-23 which dungeons count and that no gap applies, verbatim "yes, your rec"; and on 2026-11-24 the size, chosen option verbatim "Flat +4, no stacking". **Measured in the simulation on 2026-11-24**, provisionally because the gear drop rarity fix (issue #2853) was not yet in, over 2,000 campaigns in two disjoint blocks at difficulty tier 1, the `triage` policy, static surges of 8 every 90 days and resolve floor ratio 2.0: with no empire tree the board empties 7.24 times a campaign against 4.81 before, and 7.73 cities of 25 are lost against 3.51, with the win rate unchanged at 44%. A player in the Explorer tree almost never empties the board (0.13 times a campaign) and is not affected. Those figures were taken with a fall's Surge still held back by the 25-day gap the next paragraph removes. `docs/DECISIONS.md`, 2026-11-24, and issue [#2865](https://github.com/sdubois777/Cataclysm/issues/2865).

**Every Surge brings at least one Quest dungeon that still counts.** A Quest dungeon counts when the Cataclysm that sent it is still active and its objectives are not complete. When a Surge's own rolls give none, its last dungeon becomes one: of the Cataclysm that sent that dungeon when that one still needs it, otherwise of the one with the smallest share of its objectives done. This holds for the first Surge of a run, the scheduled one, the one of an empty board, the one of a city's fall and the one that a death in a Rift brings. The Surge gets no larger. When no active Cataclysm needs a Quest dungeon the rolls stand. A Surge that finds no city with room lands no dungeon at all, and then no Quest dungeon either. The project owner, 2026-12-27, verbatim: "Instead of making a guaranteed quest dungeon every 30 days, make it so at least one comes with every surge." `docs/DECISIONS.md`, 2026-12-30.

**Every city that falls brings a Surge of its own at once**, whatever the gap since the last one: two cities falling on one day bring two Surges, and a city falling on the day of the scheduled Surge brings one more. Each brings 12 dungeons where the scheduled Surge brings 24, and 15 at Heretic, and each advances the escalation as the scheduled Surge does, so the next scheduled Surge comes 90 days after it. The 12 replaces the scheduled count before the escalation's growth, the cap of 42, the lethality mode's extra dungeons and the limit of 30, which apply to it as to any Surge. It was 4 in place of 8 from 2026-12-03 to 2027-01-01. Until 2026-12-03 a fall's Surge was the scheduled size, 8: each fall's 8 hit more cities, which fell and brought 8 more, and the owner reported on 2026-12-02 that "the amount of dungeons standing seems to have gotten out of hand". The coordinating session ruled the 4 under the owner's delegation of numbers; that the growth, the cap and Heretic's multiplier apply to it are judgements of the same day, and only the static Surges at Standard were measured. `docs/DECISIONS.md`, 2026-12-03, has the measurement, and issue [#3018](https://github.com/sdubois777/Cataclysm/issues/3018). The project owner ruled it on 2026-11-24, verbatim "surges from cities falling should happen regardless". From 2026-09-14 in the simulation and 2026-10-12 in the game until then, a city that fell within 25 days of the last Surge brought none (issues #1432 and #2380, judgements made under the owner's delegation); the owner's case was an Outpost that fell at most 24 days after a Surge and brought nothing (issue #2866). **Measured in the simulation on 2026-11-24**, provisionally for the same reason and under the same conditions as the paragraph above, with the empty-board rule as it stands: at difficulty tier 1 with no empire tree a campaign's falls bring 10.58 Surges against 2.80 with the gap, 10.44 cities of 25 are lost against 7.73, and the win rate is 39.1% against 44.0%; with the Architect tree 0.87 cities are lost against 0.67 and the win rate does not move (48.9% against 48.4%); at difficulty tier 4 with no tree 23.80 cities are lost against 21.75, the win rate is 19.7% against 23.2%, and a campaign ends after 347 days against 473. `docs/DECISIONS.md`, 2026-11-24, and issue [#2865](https://github.com/sdubois777/Cataclysm/issues/2865).

  

### **Dungeon Runs**

The player enters dungeons to defeat enemies, collect loot, and prevent city loss. Each dungeon has a time-to-clear estimate, a resolve timer (what happens if ignored), floor count, modifiers, and a boss at the final floor. Deeper dungeons yield better rewards but cost more time.

  

### **Capital and Crafting**

Between dungeon runs, players return to the capital to manage gear, level up passive trees, visit NPCs, and plan their next moves. All capital services cost time, reinforcing the core tension between power investment and empire defense.

  

### **Last Stand**

If a clear path is opened to the capital, the Cataclysm boss dungeon moves there. All remaining dungeons on the map are absorbed into the boss dungeon as additional floors. Dying in the Last Stand dungeon ends the run.

  

**Ruled 2026-12-02 and 2026-12-04, not yet built (#3037): the Last Stand becomes the same sequence of boss arenas as the Cataclysm dungeon, and its floors become contributions at the same counts, limited by tier.** See "The Last Stand as arenas" under "The Cataclysm dungeon as boss arenas". What follows describes the floor dungeon the game and the simulation build today, and its measured figures stay until the arenas are built and measured. The Last Stand itself is not built in the game yet (issue [#43](https://github.com/sdubois777/Cataclysm/issues/43)).

  

**Reaching the Last Stand was designed to be effectively the end of the run**, a fight the player can win in principle and almost never wins in practice. **That design is superseded**: on 2026-10-29 the project owner accepted a balance in which a collapse is rare and the Last Stand is cleared about 1 time in 7 of those reached, verbatim "Accept today's balance". See the measured paragraph and the ruling below.

  

**From difficulty tier 2 the Last Stand has a depth limit, and the limit grows with the tier**: at most 110 floors at tier 2, 120 at tier 3, 125 at tier 4, 156 at tier 5, 188 at tier 6, 219 at tier 7 and 250 at tier 8, applied after everything below has been added. Tier 1 has no limit. Without it, at tiers 6 to 8 almost every run reached a Last Stand of 500 to 1,100 floors and none was won. The project owner chose on 2026-10-30, verbatim "Falling wins": tiers 5 to 8 are winnable for a fully invested Explorer, with the win rate falling as the tier rises to a few percent at tier 8. That superseded, for tiers 4 and up, the aim of a Last Stand cleared about 1 time in 7 at every tier. The limit first began at tier 4, which left tier 3 harder to win than tier 4; the owner chose on the same day, verbatim "Wins fall every tier", and the limits at tiers 2 and 3 were measured to make a fully invested Explorer's wins fall at every step from tier 1 to tier 8. The limit changes no reward: clearing the Last Stand ends the run as won whatever its depth. `docs/DECISIONS.md`, 2026-10-30, has the measurements.

  

**The reason it is so lopsided is that every part of it grows with how badly the run has already gone**, and a player only ever arrives here by having lost cities. The boss dungeon takes a flat bonus in floors, five more floors for every dungeon still standing when the map is swallowed, four more for every city already lost, and a power increase that also scales with the cities lost.



**Measured in the simulation on 2026-10-29 over 6,000 campaigns**, on commit `17366a34d`, in six disjoint blocks of 1,000 seeds, at difficulty tier 1, the `No tree` preset, the `triage` policy, static surges every 120 days for 5 dungeons, resolve floor ratio 2.0, escalation 0.10 per 100 days, craft 12 days for +4% of a tier width, with the Siege's city damage live and the play strategies able to see one, and with the simulation's rules of that date: an ordinary dungeon leaves after it hits its city, a Quest dungeon's timer hits its city, and a hit is sized by all of a dungeon's floors: **the Last Stand is reached in 1.9% of campaigns and cleared 1 time in 6.8 of those reached** — 17 of 116 — against a **49.0%** win rate for the Cataclysm boss dungeon the player opened by clearing quest objectives, which itself opens in **99.0%** of campaigns. A campaign is won at all 48.7% of the time. **Every simulation figure in this document carries those conditions**, because a figure taken at another tier, policy or surge size is not comparable with one taken here. The simulation's default is 5 dungeons every 90 days since 2026-10-13; these figures are at 5 every 120. **They replace figures measured on 2026-09-07**, of 45.9% reached and 1 in 24.6 cleared, **and the fall is only partly attributed**: the same campaigns with the three rules named above set as they were in September give 15.5% reached, so those three account for 13.6 of the 44.0 points and the other 30.4 are not attributed to any change. Issue [#2615](https://github.com/sdubois777/Cataclysm/issues/2615).

**Those figures describe a player with NO empire tree.** The project owner ruled on 2026-09-06 that the game should be balanced around a player fully invested in the Explorer tree; nothing on record measures that player at these settings, so these numbers are not it.

**How firmly each of those is resolved, and one of them is far less firm than the rest.** Across the six blocks the standard deviation is 0.32 points on the earned share, 0.62 on its win rate, 0.20 on the Last Stand share and 0.10 of a city on cities lost — and **8.75 points on the Last Stand clear rate, which is more than half the figure itself**. It rests on 17 clears. The six blocks run 1 in 3.7 to 1 in 20, and the pooled 95% interval is 1 in 4.5 to 1 in 10.7. Read the clear rate as "about one in seven" and nothing narrower.

**The clear rate is the softest of the five again, by a wide margin.** As a standard deviation over its own figure it is 60%, against 10.5% for the next softest, the Last Stand share. On the 2026-09-07 run it was 8.4% against 5.4%. The reason is the count: a Last Stand is now reached in 116 of 6,000 campaigns, so the rate rests on 17 clears where it rested on 112. **It is the figure to be most careful with.**

**The gap between two blocks is not a noise floor**: it is one realised difference rather than an estimate of a spread. **That comparison has not been re-made on the current model.** When it last was, on the superseded 2026-09-06 run, a two-block gap came in at a quarter of what six blocks showed; no figure for it is carried here, because none has been measured since.

**The denominator matters and is stated on purpose.** The rate above is per Last Stand *reached*. Counted per Last Stand *entered* it is higher, because some Last Stands are never entered — the campaign runs out of days first. The two denominators give different answers, so a figure quoted without one cannot be compared with anything. The owner's ruling of 2026-09-05 rests on the reached denominator, so that is the one this section states. **The entered denominator has not been re-measured on the current model**; when both were last taken together it was 1 in 70 against 1 in 84 reached.

**The owner's ruling of 2026-09-05 that a collapse should be near-fatal is superseded.** Asked on 2026-10-29 whether to keep it, with the option worded "A collapse is now rare; let the Last Stand be winnable about 1 in 7. Record that the near-fatal ruling is superseded", the project owner answered, verbatim: "Accept today's balance". The balance accepted is the one measured above: the Last Stand reached in 1.9% of campaigns, cleared 1 in 6.8 of those reached (17 clears; 95% range 1 in 4.5 to 1 in 10.7), a campaign won 48.7% of the time and 1.87 cities lost. The 2026-09-05 ruling was made when the fight was cleared about 1 in 54 of the times it was reached. The fight is now met in about two campaigns in a hundred.

**What this section carried before, and why each figure moved.** Every row is difficulty tier 1 at the settings named above; only what the row's own note names differs. They are kept rather than deleted because each was the evidence a decision was made on at the time, and because a reader meeting one of them elsewhere needs to be able to place it.

| Measured | Last Stand reached | Cleared, per Last Stand reached | Earned dungeon opens | Earned dungeon won |
| :-- | --: | --: | --: | --: |
| 2026-09-05, [#1286](https://github.com/sdubois777/Cataclysm/issues/1286), 400 campaigns | 13.5% | 1 in 54 | not stated | 57% |
| 2026-09-06, re-measured over 10,000 campaigns, **Siege city damage off** | 27.7% | 1 in 84 | 74.7% | 40.4% |
| the same campaigns, **Siege damage on** at spawn weight 15 and growth 10 | 99.1% | 1 in 19 | 2.4% | not stated |
| 2026-09-06, after [#1338](https://github.com/sdubois777/Cataclysm/issues/1338) and [#1333](https://github.com/sdubois777/Cataclysm/issues/1333), Siege still 15 and 10 | 96.3% | 1 in 26.4 | 8.1% | 41.6% |
| 2026-09-06, after [#1349](https://github.com/sdubois777/Cataclysm/issues/1349) halved the Siege, before [#1369](https://github.com/sdubois777/Cataclysm/issues/1369) | 55.7% / 56.7% | 1 in 34.8 / 1 in 31.5 | 51.2% / 48.9% | not stated |
| 2026-09-06, on `e8b33c2`, six blocks of 1,000 | 56.4% | 1 in 34.5 | 50.0% | 38.3% |
| 2026-09-07, on `a71ee1f`, six blocks of 1,000 | 45.9% | 1 in 24.6 | 54.9% | 40.4% |
| **2026-10-29, today, on `17366a34d`, six blocks of 1,000, the rules of that date; measured on the floor model; see #3037** | **1.9%** | **1 in 6.8** | **99.0%** | **49.0%** |

**The first three rows were measured against one Cataclysm, and it was always Demonic.** The simulation set the active Cataclysms to the first N of a fixed list and never varied N with the difficulty tier, so a tier 1 measurement was a Demonic measurement — and Demonic was then the one of the eight the simulation let ignore the frontier, while the Last Stand is reached by a chain of frontier cities falling. (Since 2026-11-19 the simulation's Demonic follows the front line, as the game's does, by the ruling on [#1085](https://github.com/sdubois777/Cataclysm/issues/1085).) [#1338](https://github.com/sdubois777/Cataclysm/issues/1338) corrected that on 2026-09-06: the count now follows the tier and which ones are drawn follows the character. Which Cataclysm is active moves the win rate by 13.6 points at tier 1, so the size of the correction was not assumed to be small.

**The two largest moves are both the Siege, in opposite directions.** Teaching the model what a Siege does to a city took the earned route — the way this document says a run is ordinarily won — from 74.7% of campaigns to 2.4%, and left the Last Stand happening in nearly all of them. The project owner ruled against that on [#1349](https://github.com/sdubois777/Cataclysm/issues/1349), verbatim: “Halve the rate and cut the growth”. The Siege spawn weight went 15 to 7.5 and its growth 10 points a day to 2.5; the 1% daily share of a city's maximum was left where it was, which is the separate ruling of 2026-09-05 that a siege does not care how thick your walls are. A Siege left standing empties a city in 25 / 39 / 55 / 70 days by size rather than 14 / 23 / 34 / 47, and the ordinary way to win is the ordinary outcome again. One carried by an ordinary dungeon ends when that dungeon's timer runs out and it leaves the map: measured in the simulation on 2026-10-12 over 10,000 dungeons a city size on a city at full defence, the city fell in 86.1% of cases on an Outpost, 79.0% on a Bulwark and 86.7% on a Sanctuary.

That lopsidedness does not depend on which dungeon modifiers are in the draw: measured over three different modifier pools it was 54, 55 and 54 Last Stands, won once every time. That check was made before every figure in the table above and has not been repeated on any of them.

  

**So defending the empire is worth much more than an outcome table suggests.** Preventing a city loss is not merely avoiding damage; it is avoiding a near-certain loss of the run. The number of cities lost is close to a second loss counter.

  

### **Ending a Run**

**A run ending never costs the character.** There are four ways a run ends:
defeating the Cataclysm boss dungeon, losing the capital, dying in the Last Stand
dungeon, and being killed by the corrupted double that Worn Residue produces. In
every one of them the same character plays the next run, keeping its levels, its
equipment, its class passive trees and its empire upgrade tree. Nothing that
happens in play destroys a character. The one thing that removes a character is
the player deleting it, which is described under Deleting a Character below.

  

**What a failed run costs is the run: the empire and the tier.** The empire map,
the cities, the days elapsed and the progress made toward the active Cataclysms
are all lost, and the next run replays the same tier — the same number of
simultaneous Cataclysms, **and the same ones** — rather than adding one. Only
defeating the boss dungeon adds a Cataclysm to the next run.

  

**Ruled 2026-12-02 and 2026-12-04, not yet built (#3037): the boss dungeon becomes one
boss arena per active Cataclysm, and a death in any of its arenas, or of the Last
Stand's, ends the run as failed.** Defeating the boss of its last arena is defeating
the boss dungeon. See "The Cataclysm dungeon as boss arenas". A death in any arena of
the Cataclysm dungeon ends the run in the game since 2026-12-04 (issue
[#3034](https://github.com/sdubois777/Cataclysm/issues/3034)): the next run begins at
once at the same tier, against the same Cataclysms, and its map says the last run was
lost. The Last Stand is not built yet (issue #43).

  

**Being killed by your corrupted double ends the run in the game since 2026-12-21 (issue
[#2693](https://github.com/sdubois777/Cataclysm/issues/2693)), in any dungeon.** The next run begins at once at the same
tier, against the same Cataclysms, and its map says who killed the character, on which floor of which dungeon. What
counts as the double's kill is under "What crossing it does" in section VII.

  

**Ruled 2026-12-06, not yet built: the run is won when every active Cataclysm's boss is dead**, each in its own
arena, in any order the player unlocks them. A Cataclysm whose boss is dead sends no more dungeons. See "How many
Cataclysms must be finished to unlock the Cataclysm dungeon" in section XI.

  

**The same tier means the same Cataclysms, by name and not only by count.** The
project owner settled that on 2026-09-06: a character at difficulty tier 3
facing Demonic, War and Death, who fails, restarts against Demonic, War and
Death. The order a character adds Cataclysms in is drawn once when the character
is created, described under Game Start in this section, so a replay has nothing
left to draw. This paragraph is the consequence of that rule and not a second
rule.

  

**Defeating the boss dungeon wins the run, and the same character's next run
begins at once.** Clearing the Cataclysm boss dungeon is the win. The character
is paid the first-kill passive points of section XII for the boss of the
Cataclysm its draw adds at the tier won — the third Cataclysm for a win at tier
3 — ten the first time and nothing for a boss it has already defeated, so eight
wins at tiers 1 to 8 pay the 80 that section counts. Its tier rises by one, and
it is written at the new tier. The days the walk to the boss still owed are not
run: the empire that was won is done with. The next run begins straight away at
the new tier, facing the won run's Cataclysms and the next one in the draw, with
a line on its map saying the last run was won. Ruled by the coordinating
session on 2026-11-02 under the project owner's delegation; `docs/DECISIONS.md`
has the rulings. Issue
[#1324](https://github.com/sdubois777/Cataclysm/issues/1324). Tier 8 is the top
of the ladder — "The whole climb is eight campaigns", section XII — and the
tier is held there (issue #1472), so a win at tier 8 keeps the character at
tier 8 and its next run faces the same eight.

  

**What is kept is everything held outside the run.** The character and its gear
and levels, the empire upgrade tree of its lethality mode, the account's gold and
the shared stash all survive. That is what makes the empire upgrade tree the
primary meta-progression system: a failed run still fed it.

  

**Ordinary death inside a dungeon is not a run ending.** It costs the days listed
in the lethality mode table in section II and, in Hardcore and Heretic, some
equipped items. The run continues.

  

**Dying in an ordinary or a Quest dungeon also resolves that dungeon,** at once,
and its consequence lands on its city. An ordinary dungeon then leaves the map; a
Quest dungeon stays with its timer full again, or moves. The run
still continues. Dungeon Basics in
section VIII has the rule.

  

### **What Dying Does at the Moment It Happens**

The penalty above is what dying costs. This is what dying *is*, for a character
of any kind, and it is the same three steps for the player and for a creature
until the last one.

  

| Step | Player | Enemy |
| :-- | :-- | :-- |
| 1. It is marked dead | yes | yes |
| 2. Whatever it was doing stops | movement halted, input released | movement halted, charge cancelled, collision off |
| 3. What happens then | stands back up after a delay | removed from the level on the next tick |

  

**Nothing attacks, heals or otherwise selects a character that is marked dead.**
A corpse is neither an enemy nor an ally. This is a rule about target selection
rather than about damage: a hit already in flight still resolves, because a
projectile outlives whoever fired it.

**A blow a creature has not yet struck is not struck.** A creature killed between
starting a swing and the swing connecting lands nothing, whether the swing is its
own or a player's skill it casts, as the Corrupted Stalker and the Worn Residue
double do (issue #2877); a projectile it has already fired still lands. A player's
waiting blow is left as it is: the owner answered issue #1549 that it is not
important.

  

**A player comes back whole.** No amount of health is carried over from the death
and none is withheld. What a death costs is measured in the world — days off the
empire clock, and equipment in the two harder modes — and not on the character,
which is the same reasoning that makes an ordinary death continue the run.

  

**A death clears everything temporary on the character.** Every temporary buff,
debuff and stack goes, including a stack built up through a passive node and the
Masochist's health debt. What the passive tree and equipment grant keeps working,
and so does anything that says it is permanent, unless it lasts only for the
dungeon: a death ends the character's time in that dungeon, so an effect limited
to it ends there. Ruled by the project owner on 2026-09-10; `docs/DECISIONS.md`
lists every data row that says permanent and what the ruling does with it.

  

**The delay before standing back up is 3 seconds, and it is provisional.** It is
long enough that the death reads as an event rather than a flicker, and short
enough that dying repeatedly while testing is not tedious. Nothing else in the
design depends on the figure. It is expected to change once there is something on
screen at the moment of death, which there is not today.

  

### **Deleting a Character**

**A player can delete a character, and that is the only thing that removes one.**
Nothing that happens in play does. Dying costs days, and in Hardcore and Heretic
some equipped items, and the run continues. A run ending costs the run. Both
leave the character to play again. Deletion is deliberate, it is chosen from
outside a run, and it is the whole of the answer to what can lose a character.

  

**Deleting an ordinary character costs that character and nothing else.** Its
lethality mode's empire upgrade tree, stash, gold and market are untouched,
because none of them ever belonged to the character: they belong to the account,
held once per lethality mode per population. A player who deletes every character
in a mode and then makes a new one there finds the tree exactly as it was left.
That is what the genre does — deleting a Path of Exile character leaves the
account's stash and its atlas progression intact.

  

**Deleting a Solo Self-Found character destroys its private empire tree with
it.** That character is the only owner of its tree, so there is no account left
holding it and no successor that takes it over. Everything belonging to that
character alone goes with it.

  

**Every Solo Self-Found character starts its tree from nothing, always.** There
is no case in which one inherits another's, whether the earlier character is
still being played or was deleted.

  

**So a tree survives everything except the player choosing to end it.** A failed
run feeds it, a death keeps it, and being consumed by Worn Residue keeps it.
Deletion is the single exception, it applies only to a Solo Self-Found
character's private tree, and it is the player's own act rather than an outcome
of play.

  

### **How Many Characters an Account Holds**

**An account holds 24 characters, as one pool.** Every character counts against
the same 24 whatever its population, whatever its lethality mode and whether or
not it is Solo Self-Found. There is not one allowance per partition.

**Nothing raises it.** No empire upgrade node grants a slot, no city upgrade
grants one, and none is sold. Deleting a character is the only way to free one,
which is the second reason deletion exists.

**Why one pool rather than one per partition.** Everything this design partitions
by population and lethality mode — the stash, the auction house, gold, the empire
upgrade tree — is something characters *share*. A slot count is not shared
between characters; it is a count *of* them, so the partition does not apply. It
also means the number does not have to be restated if a seasonal league ever
becomes a fourth axis.

**Why 24.** It matches the free default in Path of Exile 2, which is the surveyed
game with the most partitions and the deepest build-crafting, and it exceeds
Diablo IV's 14. It is also the number of classes, so one of every class fits at
once. The number is a tuning value; the rule is that it is one pool and nothing
buys more.

  

## **Combat System**

### **Real-Time Action**

Combat is real-time top-down action. Players must read and dodge telegraphed enemy attacks, manage their Fervour, the resource every class shares, and deploy their skill kit strategically. Positioning matters — some skills reward melee range, others reward distance, and AOE threats punish clustering.

  

### **Skill Slots**

Each player has seven skill slots: basic attack, heavy, special, support, aura, movement and ultimate. Those are the defaults rather than restrictions, and `game/Data/SkillSlots.csv` holds the same seven. The basic attack is on the left mouse button and is enhanced by all damage types present.

  

The equipped weapons determine the **pool** of skills a player can draw from, not the contents of each slot. Each equipped weapon contributes the skills of its own weapon type paired with each damage type that weapon carries itself; a damage type carried by one weapon does not pair with the other weapon's type. A War Crossbow beside a Fist carrying Death and Chaos gives the War Crossbow's skills and the Death Fist's, and not the Death Crossbow's or the War Fist's. Chosen by the project owner on 2026-12-03 ("Each weapon its own types"), replacing the earlier rule that every combination of an equipped weapon type and an available damage type contributed. The player then chooses which skills to use and assigns them to slots.

  

A player carrying several damage types will have far more skills available than slots to hold them. Choosing which of them to take is part of building a character, and it is why gear that widens the pool is valuable even when its raw statistics are no better.

  

**THE SKILLS PAGE LISTS THE POOL IN COLUMNS, ONE PER SLOT A SKILL WAS MADE FOR:** Basic, Heavy, Special, Aura, Ultimate, Movement, and then Support, last. A skill moved to another key stays in its own slot's column, because that is where a player looks for it by kind. Asked for by the project owner on 2026-12-03, because a page that was one list of every skill was "hard to search through when you've got 4+ damage types available"; Support, which the owner's list left out, was ruled the same day to go at the end.

  

**A SLOT IS A KEY, AND NOTHING ELSE.** Any skill from the pool may go in any slot. The names in the table below say what a slot is usually used for and what key presses it; they do not restrict what may be put there. A player who wants two heavy attacks and no aura may have them.

  

**WHICH MEANS A SKILL CARRIES ITS OWN DAMAGE, COOLDOWN AND MANA COST.** Those used to come from the slot, so the same skill would have been worth 250% of weapon damage on the right mouse button and 400% on R. A skill is worth what it is worth wherever it is put. Decided 2026-08-22; see the entry in `docs/DECISIONS.md` for what it costs.

  

**A MATCHED PAIR OF WEAPONS CHANGES NOTHING HERE.** Two weapons of the same type carrying the same damage types contribute the same skills, so the pool is what one of them would have given and there is no choice to make. The choice appears the moment the two differ in either.

  

**A CHANGE OF WEAPONS NEVER TAKES A SKILL OFF A KEY WHILE IT IS STILL IN THE POOL, except to give the key back to the skill a weapon took from it.** Ruled by the project owner on 2026-11-24 (issue #837); the exception by the coordinating session on 2026-12-24. Putting a second weapon on adds its skills to the pool and leaves every key as it was, so the keys never change because of which hand a weapon went into; taking a weapon off changes only the keys whose skills it took with it, each taking the next skill in the pool made for it. A key the player has not chosen for holds a skill that does something before one that is not built yet, and the skills the game put on keys by itself are remembered and saved with the character, as the player's own choices are. A choice whose weapon is off is kept and returns with the weapon, across a save and a load as in play. A skill the game put on a key by itself returns with its weapon too, when what took its place came from a weapon that was already worn then, or is gone itself. A skill of a weapon put on later keeps its key as long as that weapon is worn, and so does one the player has chosen for the key meanwhile. A load forgets what left, so then the weapon brings nothing back.

  

| Slot | Description |
| :-: | :-: |
| Basic Attack | Left mouse button — augmented by all damage types on the weapon. Can be a damage source or resource generator depending on build. |
| Heavy Attack (RMB) | No cooldown: each use takes 1.2 to 2.2 swings at the weapon's own attack speed, so attack speed shortens it. More impactful hits with slower or longer animations. Often the primary damage button. |
| Special (Q) | Highly varied — traps, deployables, grenades, pets, terrain effects. Defines playstyle more than any other slot. |
| Support (W) | Buffs, shields, stances, curses, banners. Shorter to medium duration utility. |
| Aura (E) | Persistent AOE effect centered on the player. Reserves a percentage of maximum mana (of maximum health under Water to Blood) while active, and costs nothing per second. Toggled on and off, by a key that has just gone down and never by one that is held. While it is on, its box on the skill bar has a border in its damage type's colour; so has a buff's that is held as an aura. |
| Ultimate (R) | High-impact, long cooldown. Reserved for critical moments or boss phases. |
| Movement (Space) | Gap closers, escapes, repositioning tools. Some also deal damage or deploy effects on use. |

  

### **What a Skill Is Worth**

Every skill deals a percentage of **weapon damage**, which means the weapon's own damage plus any flat added damage from gear. That is what makes flat added damage affixes worth taking.

  

**The Basic Attack is 100% by definition, and every other slot is measured against it.** It is the ordinary hit, so it is the figure the damage target in section VI refers to and the one every affix value was fitted to.

  

**How far it reaches comes from the weapon**, and is stated per weapon type under Skill Acquisition in section V. It is the one slot whose behaviour is not a row in the weapon-and-damage-type matrix, because it does not vary by damage type.

  

| Slot | Typical | Range | Why |
| :-- | :-: | :-: | :-- |
| Basic Attack | 100% | fixed | Free, and on the left mouse button. It is weapon damage. |
| Movement | 100% | 75–150% | Some also deal damage, so an ordinary hit is the right middle. |
| Support | 0% | 0–100% | Buffs, shields, stances, curses and banners usually deal none. |
| Aura | 25% per second | 10–40% | Persistent and toggled, reserving mana while active. An aura deals damage only when it states a figure. |
| Special | 150% | 100–250% | Traps, deployables, grenades and pets. The most varied slot. |
| Heavy Attack | 250% | 100–350% | The primary damage button, with no cooldown and a use of 1.2 to 2.2 swings (2026-12-16). |
| Ultimate | 400% | 300–500% | Long cooldown, reserved for critical moments. |

  

**EVERY SKILL STATES ITS OWN FIGURE, AND THE TABLE ABOVE IS WHAT A SKILL FOR THAT SLOT IS TYPICALLY WORTH.** It is guidance for whoever writes a skill rather than a rule the game applies. Four skills already stated their own before this was general: Skull Splitter says 500% weapon damage, Annihilator says 300% for its closing blow, Bulwark caps stored damage at 200%, and Haymaker's wall impact adds 100%. **The Ultimate range above is exactly those two Ultimates**, so it is read off the design rather than chosen.

  

**A SKILL THAT DOES MORE THAN HIT GIVES UP HIT FOR IT, AND A SKILL THAT REACHES MORE DEALS LESS TO EACH TARGET.** Ruled by the owner on 2026-12-03 ("3 is the correct way, it's what makes every skill interesting and makes people want to play different builds instead of the 5 op builds every season"). Each skill's figure is solved so that what one use of it is worth, at the reference conditions, fits a budget: the slot's figure, scaled by the square root of how far the skill reaches against the slot's middle skill, and raised a tenth for a skill that needs a setup, costs its user health or is charged while standing still. What the use is worth counts its hit at the conditions it rewards (from behind, against armour, on a burning target), its ground, its ailment, a debuff that raises the damage its target takes, its control, and what it does to minions or on a kill. One scale per slot keeps the slot's middle skill at the slot's figure, so the method moves damage between skills and does not cut the slot. Two skills share a figure only when they do the same thing. A roll keeps its spread around the new figure and a ramp keeps its ratio. **The Heavy slot is set this way first**: its 38 strikes and projectiles run from 106% (Sentence) to 311% (Gut Wire), which is why its band opens to 100%. The other slots keep their figures until their turn. The method, its reference conditions and every judgement are in `tools/skill_damage.py` and `docs/DECISIONS.md` (2026-12-03, per-skill damage).

  

**AN ULTIMATE THAT KEEPS ITS USER FROM ATTACKING DEALS 450% FOR EVERY SECOND IT LASTS**, to an enemy that takes every strike. The owner's ruling of 2026-12-21, after they had found that such an Ultimate "does basically nothing, which feels pretty bad considering the cost": all its strikes together dealt about what one hit of the slot's 400% deals, although its user can use nothing but movement skills and auras until it ends. Built for all eleven on 2026-12-22:

| Ultimate | Weapon | To one enemy | In all | Lasts |
|---|---|---|---|---|
| Everywhere at Once | Demonic Dagger | 13 × 140% | 1,820% | 4 s |
| Danse Macabre | Death Sword | 13 × 140% | 1,820% | 4 s, up to 8 |
| Bladestorm | War Sword | 7 × 195% | 1,365% | 3 s |
| Annihilator | War Greataxe | 7 × 150% + 300% | 1,350% | 3 s |
| Pyroclasm | Demonic Greataxe | 7 × 150% + 300% | 1,350% | 3 s |
| Pandemic | Pestilence Fist | 7 × 150% + 300% | 1,350% | 3 s |
| Whirlwind of Steel | War Whip | 9 × 200% | 1,800% | 4 s |
| Many Arms | Void Whip | 9 × 200% | 1,800% | 4 s |
| The Whole Weight | Demonic Greatsword | one blow | 1,350% | 3 s of wind-up |
| Worldbreaker | War Warhammer | one blow | 675% | 1.5 s of wind-up |
| Pale Rider | Death Spear | one blow | 675% | 1.5 s of riding |

**It costs what one hit of 400% over its reach costs**, plus half its ground; a flicker (the first two) is priced as reaching one enemy. **An Ultimate that leaves its user free to attack keeps its figure**, because its damage comes on top of theirs. So does a copy: when a trap, a gadget or an enchantment uses one of the eleven for its owner, that use deals 400% in all.

**What these Ultimates do besides, since the same day.** Every Ultimate waits until a running skill has ended, as every skill but a movement skill and an aura does, whatever its own shape is. The one exception is Iron Fortress in the hands of a player with four points in the Saboteur's Field Engineer. While the two flickers have no enemy left within reach their user can use any other skill too, and that ends the flicker and its safety; if new enemies come within 10 meters it goes on to them. A flicker's cooldown starts when it ends. Burning ground does not hurt a character while nothing can touch it. `docs/DECISIONS.md`, 2026-12-22.

  

**IT USED TO BE THE OTHER WAY ROUND AND THAT IS WHY THE TABLE READS AS IT DOES.** A skill had no damage figure of its own: `game/Data/SkillSlots.csv` held one per slot and the game applied it to whatever skill sat there. That worked while a skill could only go in the slot it was designed for. Once any skill may go in any slot it stops working, because a skill's power would follow the key rather than the skill. Decided 2026-08-22.

  

At difficulty tier 8 that puts an ordinary hit at 1,681, a Heavy Attack at 4,202 and an Ultimate at 6,724 — the last being more than an average Common enemy's entire health.

  

**EVERY FIGURE ABOVE IS THE SKILL AT LEVEL 1.** A skill levels as it is used ("What a Skill Levels", section V), and each level multiplies its percentage by 1.0567, so at level 20 it deals 2.85 times its figure: a Heavy Attack's 250% is 712%, an Ultimate's 400% is 1,140%, and at tier 8 they hit for 11,974 and 19,160. **The Basic Attack does not level**, so it stays 100% of weapon damage, which is why the Damage Target and every affix fitted to it do not move. The owner accepted that end-game rise for skills on 2026-11-19 (issue #2764).

  

**AN AURA DEALS DAMAGE ONLY IF ITS DESCRIPTION SAYS SO, AND THE FIGURE IS THEN ITS OWN.** Ruled by the owner on 2026-11-24 (issue #2875, "No damage unless stated"). An aura whose row states no Damage Percent deals none, on whichever key it sits: it is its burn, poison, curse, pull or ally bonus and nothing more. It never takes the Aura slot's 25%, which is what an aura that does state damage is typically worth. Seven auras on the Aura key state none: Exposing Light, Miasma, Feeding Dark, Pall of Ending, Unreason, Gnawing Want and, since it was given its shape on 2026-11-25, Blood and Iron. **Conflagration states 10% of weapon damage a second**, below the 15–40% band this table gave until the owner's ruling on issue #2869 opened it to 10%. **Living Pyre**, an aura made for the Ultimate key, **states 66.67% a pulse**: the Ultimate's 400% spread over its six pulses, the owner's ruling of 2026-11-24 ("400% spread over 6 pulses"), still raised 8% by every hit its holder takes.

**THE THREE DAMAGE-TYPE AURAS EACH HELP THEIR SIDE DIFFERENTLY**, the owner's rulings of 2026-11-25: "I think we should avoid making all of the aura's kinda samey". **Pall of Ending** (Death): you, your minions and your allies within it deal 10% more damage, a separate multiplier ("make it 10% more and I'm good with it"), while enemies within it deal 15% less damage while they stay and for 5 seconds after they leave. **Conflagration** (Demonic): when a burning enemy dies within it, its burn passes to the nearest other enemy within 4 metres, as your burn, with the seconds it had left ("Go with A"); its allies' 8% increased damage is gone. **Blood and Iron** (War): enemies within its 10 metres lose 10% of their armour and 15% of their movement speed, and you and your allies within it cannot be slowed and move 15% faster ("Go with A"); it reserves mana while on, as every aura does. Each enemy effect and the speed last two seconds after an enemy or ally leaves. **And an immunity to Slow now does what it says**: whoever is immune to Slow ignores every movement reduction, which makes Grave Shroud's, Fevered Blood's and Living Pyre's immunity, written in their rows since they were designed, take effect.

**THE VOID'S AURA IS FEEDING DARK**, the owner's choice of 2026-12-21 out of three ("Feeding Dark sound sgood"), in place of Undertow: "Open a hunger in the ground 10 meters around you. When an enemy dies within it, you recover 2% of your maximum health and the remaining cooldowns of your skills become 0.5 seconds shorter. The same happens each time a Boss within it has lost 2% of its maximum health. Reserves part of your maximum mana while active." It moves no enemy, so none of the Void's drags is made shorter by it, as every drag was by Undertow's. The health counts as a healing skill's, so Feeding Dark is the third healing skill beside Living Pyre and Blood Pyre. It does not matter who kills the enemy. A death inside a follower's ring (Hive Mind, below) pays the player, and one death pays once however many rings it is in. A Boss pays only for health it lost inside, once for each 2%, and never again for health it healed back and lost a second time; its death pays as every death does. If the aura is too strong with large groups, the half second is lowered first. **Undertow is no player's skill any more**: Ysolde the Starless, the Void's Corrupted Stalker, keeps it, in a row whose weapon type is "Stalker" (section VIII, the Corrupted Stalker).

**UNDER THE RITUALIST KEYSTONE HIVE MIND EVERY FOLLOWER CARRIES A COPY OF EACH AURA THE PLAYER HAS UP**, the owner's Ritualist tree edit of 2026-12-20: "each one replicates your auras". Each copy is a separate aura source with the aura's own radius around that follower, under exactly the rules above and no exception to them, from the owner's messages that day: "the auras your minions carry stack on enemies otherwise there's no point", and "if I want to give all of my minions conflagration, I expect all of those auras to be doing damage". **So every copy's damage pulse hits**: an enemy inside three rings takes three pulses. **A named effect or ailment is strongest-wins, as it is between any two sources**, so three Shred rings lay one Shred at its normal strength, and Blood and Iron's share is the larger rather than the sum: "We don't need to scale the effects like armor reduction and stuff". The player instigates every copy's blow. Pulls and knockbacks come once, from the player's own ring, and allies are helped once, from the player's ring. A copy stands around every follower, thralls included. `docs/DECISIONS.md`, 2026-12-20.

  

### **What a Skill Costs**

Two things limit how often a skill is used: a cooldown in seconds, and a mana cost. **Each skill states its own** (ruled 2026-12-03), priced from what one use of it delivers, so a bigger skill costs more and comes back more slowly. The stat source table above already says the base cooldown comes from the skill being used.

  

**The table below is the slots' reference figures, not what a skill pays.** It is what a typical skill in each slot was designed around, and the pricing method is built on it: a damage skill pressed on cooldown spends 10 mana a second, the Heavy Attack 10 for every second of its use at the weapon's own attack speed (the slot's reference: 12 for a use of 1.5 swings; 2026-12-16), and an Ultimate is priced against a 400% hit over a 6 m area at 150 mana and 20 seconds. An Ultimate that deals 450% a second (above) costs what one hit of 400% over its own reach costs, however often it strikes: 234 mana and 31.3 seconds for Many Arms, the only one so far (2026-12-21). The method, its constants and every judgement made on top of it are in `docs/DECISIONS.md` (2026-12-03) and `tools/skill_costs.py`. The game still falls back to a slot's figure for a skill stating none; since that ruling no named skill outside the Aura slot does. **A skill whose damage is set per skill (the Heavy slot, so far) is priced from its budget rather than from its hit**, so two skills worth the same cost the same and a skill does not also save mana for the hit it gave up; the slot's average cost stays where it was. **A ground counts for half its duration**, since an enemy does not stand in it the whole time; that is a judgement, made with the per-skill damage ruling.

  

| Slot | Cooldown | Band | Mana |
| :-- | :-: | :-: | :-- |
| Basic Attack | none | — | restores 6 on hit |
| Heavy Attack | none | — | 12 a use; a use takes 1.5 swings |
| Support | 4s | 2–10s | 25 |
| Special | 5s | 3–10s | 40 |
| Movement | 5s | 3–10s | 20 |
| Ultimate | 20s | 12–40s | 150 |
| Aura | none | — | reserves 25% of maximum mana while on; nothing per use |

  

**Three slots have no cooldown, and each has a different reason.** The Basic Attack has no cooldown because the weapon's attack speed already sets how often it can swing. The Heavy Attack has none since 2026-12-16 because its use takes 1.2 to 2.2 swings, which attack speed shortens; that is its wait, and it pays mana each use. The Aura is a toggle, so there is nothing to wait for; it is paid for by reserving mana instead. Every other slot waits.

  

**Mana costs are flat numbers, and the same number for every class.** That is what makes a large mana pool worth having: it buys more casts of the same skill rather than paying a proportionally larger price for each one. Every source of maximum mana is pure gain for the same reason — the Mind attribute, two affixes and a hybrid.

  

**The numbers above are quoted at level 100, and scale down with character level**, all but the Aura's reservation, which is a percentage of maximum mana and is described below. A cost that never moved would be crippling at level 1 and beneath notice at level 100, because a Ravager's mana pool runs from 40 to 436. Costs ride the default mana progression, so a skill takes the same share of a pool at both ends. What the player reads is still a flat quantity of mana. **They are also quoted at skill level 1.** The skill's own level raises its mana cost by 1.0216 a level, to about 1.5 times at skill level 20 (the owner's ruling of 2026-12-21; "What a Skill Levels" in section V).

  

### **The Basic Attack Restores Mana, and This Is Not a Generator**

  

The basic attack returns 6 mana each time it lands. At a typical 1.3 attacks per second that is about 8 mana per second while fighting.

  

**This is deliberately not the generator and spender pattern**, which players of that pattern describe as casting a weak skill about five times to afford one real one. Two things prevent it here.

  

  - **The basic attack is one button and no rotation.** It is held on a target rather than pressed repeatedly, and it is income for being in a fight rather than a filler action.
  - **At skill levels 1 to 3 the Heavy Attack is affordable from mana regeneration alone.** Used again the moment each use ends, at a weapon's base attack speed, it costs about 10 mana per second against the 10.9 per second a character regenerates at level 100. It works with no basic attacks landing at all. From skill level 4 a level 100 character spends more than it regenerates: 12.6 mana per second at skill level 10 and 15.6 at skill level 20. Used without a pause at skill level 20 it empties a full pool of 644 mana in about 137 seconds. To go on without end, the player spends about a fifth of the time on the basic attack instead, about two swings for every five Heavy Attacks; the two cannot be used at once. That is still far from five weak uses for one real one. Until 2026-12-21 a skill's level lowered its mana cost, and regeneration alone paid for the Heavy Attack at every level.

  

**What this produces at level 100, with no gear and no attribute points:**

  

| Class | Mana | Regen | Income while fighting | Everything on cooldown lasts |
| :-- | :-: | :-: | :-: | :-- |
| Ravager | 436 | 10.9/s | 18.6/s | 25s |
| Ritualist | 1,278 | 26.8/s | 34.6/s | effectively unlimited |
| Masochist | 644 | 10.9/s | 19.6/s | 39s |

  

Using every skill the moment it returns costs 36.15 mana per second at the slots' reference figures, the Heavy Attack's 12 every 1.5 swings of a weapon striking 1.3 times a second among them (35.75 until 2026-12-16, when it was 15 every 1.5 seconds), the same for all three classes because the costs are flat. With each skill's own figures it depends on the weapon: across the 38 weapon kits, one weapon's five priced skills cost 17.2 to 37.5 mana per second, 34.1 at the median (measured 2026-12-03, before Heavy skills lost their cooldowns; not measured since). **Those are skill level 1's costs.** With every skill at level 20 the reference kit costs 54.3 mana per second, and everything on cooldown lasts a Ravager 12 seconds, a Masochist 19 and a Ritualist 65. So at skill level 1 a character can spend everything for roughly half a minute and must then choose which skills to keep using. The Ritualist is the exception and is meant to be: sustaining its whole kit is what its mana pool and regeneration are for.

  

**An aura reserves mana while it is on, and costs nothing else.** Switching one on costs nothing, and it costs nothing a second. While it is on it reserves **25% of maximum mana at skill level 1**. The aura skill's own level lowers that by the factor every reserve and Fervour cost has, 0.9642 a level, to **about 12.5% at skill level 20**. A percentage, because the owner asked for one on 2026-12-02 (issue #3021): "Aura abilities should change to be a % of your maximum mana I think". What makes auras easier to hold as a character grows is therefore the aura's own skill level and the stats that lower a reservation; more maximum mana does not lower the share an aura takes.

  

  - **Reserved mana cannot be spent.** Maximum mana is unchanged. Current mana is held at or below the maximum less what is reserved, and regeneration refills only to that ceiling. A condition that reads a percentage of mana reads it against the unreserved maximum.
  - **Switching an aura on needs room against the maximum**, not against current mana: the unreserved maximum must be at least the aura's reservation.
  - **A held aura's reservation follows the skill and the stats while it is on.** A skill level gained, or a reduction put on or taken off, moves it at once (ruled 2026-11-27), and a change to maximum mana moves it within a second. If it grows past what is unreserved, current mana is held to the new ceiling and the aura stays on; only when the auras together would reserve more than the whole maximum is the newest switched off. A maximum that falls switches none off, because every reservation falls with it.
  - **The key an aura sits on does not change its reservation.** A skill keeps the numbers of the slot it was made for on any key (ruled 2026-10-25), and the Ultimate key has no doubling of its own: the draft that said it did was corrected on 2026-11-27. Timed auras such as Living Pyre reserve nothing and pay their slot's cost once.
  - **Under Water to Blood**, where maximum mana is 0, an aura reserves the same percentage of maximum health instead (ruled 2026-12-21; the same number of points until then). **Reserved health counts as missing health**, because every condition reads health against the whole maximum. So two auras at skill level 1 hold half of the health, and every effect that works "at or below half health" is then always on. That is the rule as it stands and it costs half the health; it could be too strong, and play will say. At skill level 2 two auras hold a little less than half, and three auras hold half or more up to skill level 12. One point of health always stays unreserved, so four auras at skill level 1, which is the whole of it, do not fit. Health that a worn row reserves ("80%-99% of your health is reserved", "Each minion reserves 100-500 hp") is not room for an aura either: with too little left the aura cannot be switched on, and putting such a row on switches the newest aura off (ruled 2026-12-21). The row that lets a skill spend 3 health for each mana when mana is short does not apply to a reservation, which is not a payment that runs short (ruled 2026-11-27).
  - **Three stats lower it**, in this order: `mana_reserve_reduction`, points of percentage off each aura ("Each aura you hold reserves 2.5%-7.5% less of your maximum mana"); `mana_reserve_percent_less`, percents that are summed, a negative one raising the reservation; and `mana_reserve`, "more" rows that each multiply. The summed percent reduction stops at 75%, and no aura reserves less than 1 mana. **The same 75% cap holds for Fervour's summed reduction.**

  

The project owner asked for it on 2026-11-27, choosing "Reserve, don't drain": "I think we may need to adjust the mana cost of auras across the board. I have a lvl 100 character with 500+ mana and I can't even keep my auras going. That feels a bit extreme. It should be difficult to maintain them at low levels, but get easier. Players will likely be running more than one at a time, and right now that's impossible." **The numbers -- 25%, the halving by skill level 20, the 75% cap and the floor of 1 -- are the coordinating session's rulings within the owner's delegation**, not the owner's own, and are first guesses. Path of Exile reserves percentages of mana the same way: 50% for Wrath, Hatred, Grace and Determination, 25% for Herald of Ash and Herald of Ice. From 2026-11-27 to 2026-12-21 an aura reserved a flat 50. Until 2026-11-27 an aura drained 20 mana a second instead, scaled with character level like every other cost, so at level 100 only the Ritualist's regeneration could keep one on.

  

**How many auras fit, with no gear and no attribute points**, by the auras' own skill level, keeping enough unreserved mana for one Ultimate and one Special at skill level 1's costs (190 at level 100). The Default line is every class without its own mana line: the Masochist, Shadow, Soul Collector, Bulwark and Berserker. The counts at skill level 1 are the same at character levels 1, 20, 50 and 100, but for the Singularity and the Saboteur, who fit 3 at character level 1. The stats that lower a reservation raise these counts. More maximum mana raises them only by making the Ultimate and the Special a smaller share of it, and never past the last row.

  

| Class line, at character level 100 | Aura skill level 1 (25%) | 5 (21.6%) | 10 (18.0%) | 15 (15.0%) | 20 (12.5%) |
| :-- | :-: | :-: | :-: | :-: | :-: |
| Default line (644 mana) | 2 | 3 | 3 | 4 | 5 |
| Ravager (436) | 2 | 2 | 3 | 3 | 4 |
| Singularity and Saboteur (753) | 2 | 3 | 4 | 4 | 5 |
| Necromancer (961) | 3 | 3 | 4 | 5 | 6 |
| Avatar of Madness (1,070) | 3 | 3 | 4 | 5 | 6 |
| Ritualist (1,278) | 3 | 3 | 4 | 5 | 6 |
| Any class, the whole pool given to auras | 4 | 4 | 5 | 6 | 7 |

  

### **Skill Acquisition**

Skills are not unlocked through a skill tree: which skills a character has is determined entirely by weapon type and damage type. Changing your weapon changes your available skill set. **A skill does level as it is used** (issue #2764, the project owner's ruling of 2026-11-19, "I like the idea of skills leveling as you use them"), up to level 20, and each level multiplies its damage percentage by 1.0567; "What a Skill Levels" in section V says how. This keeps the skill system tightly coupled to itemization and makes gear drops feel meaningful beyond raw stat comparisons.

  

### **Tactics and Strategy**

Players must pay attention to enemy telegraphed attacks to stay alive. Some classes possess enemies or summon minions, others kite using movement and deployables, and others wade in relying on armor, block, and sustain. Builds emerge from the intersection of weapon type, damage type, passive tree investment, and enchantment choices.

  

## **Passive Class Trees**

### **Overview**

Each damage type unlocks three class passive trees. Players can spec into one class per damage type available on their weapon. If a player has multiple damage types, they can multiclass across multiple trees simultaneously, spending the same shared pool of passive points.

  

Each class tree has approximately 74 nodes, 15 keystones (the Shadow has 16: Quick Ward replaced a basic node, the owner's edit of 2026-12-20), 4 capstone tiers (at 25/50/100/200 points), and a total of ~440 spendable points. The per-character point budget is 230, meaning players invest in roughly 53% of any tree — specialization is required.

  

### **Node Types**

| Type | Description |
| :-: | :-: |
| Basic Nodes | Scaling stat nodes with per-point benefits and threshold bonuses at mid-investment. Most of the tree. |
| Keystones | Single-point investments that fundamentally change how a mechanic works. Build-defining. Require full investment in a parent node. |
| Capstones | One per tier (25/50/100/200 pts). Player chooses one of three options per tier. Escalating power from identity declaration to god-tier mechanics. |

**Every point pays, and a threshold comes on top.** Each point put into a basic node gives something from the first point: no node needs several points before it pays anything. A per-point value may be a decimal: Brutal Determination reads "+0.5% Life Leech per point", 5% at ten points. No node says "for every N points". A bonus at mid-investment, "At N points: ...", is granted whole from that point and is welcome beside a part every point pays. The project owner, on 2026-12-20: "I don't mind threshold nodes, I think they're interesting ways to encourage players to invest more into nodes they otherwise wouldn't. However, they have to also provide something for every point invested. So the only effect can't be, "at 10 points 50% more damage" because that means you get nothing for 9 of those 10 points." That ruling reversed the choice of 2026-11-24 of whole-number steps "for every N points" over values below 1. The every-point-pays batch ([#3480](https://github.com/sdubois777/Cataclysm/pull/3480)) rewrote the last such nodes as one row a point with the same total at full points, and `test_no_node_says_for_every_n_points` fails on any node sentence that says it.

**Keystones are upgrades by default**, and a tree keeps at most one or two that convert one thing into another; the Masochist's are The Reckoning and Point of No Return. **Each tree names a core count, and one option at every capstone tier scales with it**: the Masochist's Fervour held, the Ravager's enemies within 4 metres, the Ritualist's and the Necromancer's minions held, the Berserker's maximum Fervour, the Saboteur's traps and gadgets on the battlefield. **A trap or a gadget is not one of the Ritualist's "minions held"**, since 2026-12-21: the eight nodes and options of that tree which count minions say "not counting traps and gadgets", and its other minion nodes go on reaching both. A mechanic of the class's own belongs on a keystone or a capstone, with one recorded exception: the Ritualist's starting node keeps "cursed enemies rise as imps", because that is how a Ritualist with no summon skill fills Fervour at all. Ruled 2026-11-24; `docs/DECISIONS.md` has the entry.

**"Cannot be reduced" drops each reducing effect on its own and keeps every bonus.** The Ravager's Relentless reads "Your Movement Speed and Attack Speed cannot be reduced by any effect": every row that would lower either speed is ignored, one by one, and every increase still counts, so +12% beside -40% gives +12% for both speeds, and Cripple and Wither do not slow the holder at all. It is not a floor at the character's own speed, which would take the earned 12% away with the slow. Unstoppable and Nothing Moves You share the movement half of the rule: both read "nothing lowers your Movement Speed", Unstoppable while an enemy is within 4 metres and Nothing Moves You at 50 or more Fervour. The Necromancer's Ringed in Bone reads "nothing lowers your Movement Speed except using a skill" while five or more minions are within 6 metres: it stops every slow, and the slow of the character's own skill use stays. A character without any of them sums its speed rows as every character does. Ruled by the coordinating session on 2026-11-24.

**"Melee range" in a node is 4 metres.** Warmonger's "each enemy within melee range" counts enemies within 4 metres of the character, the reach the trees already use for enemies near a character in melee: the Ravager's core count of enemies within 4 metres, and Reprisal Wave's sphere. Ruled by the coordinating session on 2026-11-25.

  

### **Class Resource Systems**

**Every class shares one resource, called Fervour.** What differs by class is how it is filled and what it is spent on. Those are central to how a class plays — they are not optional stat bars, they are the engine of the build.

**Why one bar rather than one per class.** A two-handed weapon can roll 8 damage types, and a character takes one class in each, so one character can be in 8 class trees at once. Eight separately-generating bars is not readable. The pattern in shipped games is that per-class resources and multiclassing are alternatives rather than companions: Diablo 3 and Diablo 4 give each class exactly one unique resource and do not let a character be two classes, while Path of Exile lets one character reach almost any passive and gives every character the same resources. Decided 2026-08-25; `docs/DECISIONS.md` has the reasoning.

**Each tree grants generators and spenders, and a character in several trees has several of each.** That is what multiclassing buys here. A character in the Berserker and Masochist trees fills one bar from critical strikes and from health lost, and can spend it on either tree's abilities.

**Fervour does not decay.** A class may add a rule that changes that, and it says so on its own starting node rather than the resource carrying it. That is deliberate: a class whose bar empties fast is buying that with how fast it fills, and a class that wants to hold Fervour in reserve for its own abilities can.

**Every minion, gadget and trap the player makes reserves Fervour.** A reservation is a standing claim on the pool for as long as the thing it paid for is out, not a cost paid once. A skill that makes one states it as `FervourReserve` in `game/Data/WeaponSkills.csv`: Subjugate reserves 30 for each Common thrall, and more for a rarer one (below), Summon Imp 10 for each imp, and Bolt Turret, Ballista and Iron Fortress 5 for each gadget, so Iron Fortress's five deployables reserve 25 between them. What no skill makes reserves its kind's own figure, held in code beside that kind's other numbers, since the owner's ruling of 2026-11-20 that every gadget, trap and minion reserves some and the amount differs by what it is (issue #2787):

| Kind | What makes it | Reserves each |
| :-- | :-- | --: |
| Risen imp | The Ritualist's starting node, when an enemy carrying the player's curse dies | 10, Summon Imp's figure, read from its row |
| Imp raised by a necrosis kill | An enchantment | 5 |
| Warhound | Warlord's Will, six pieces | 5 |
| Tyrant's Minion | Tyrant's Chains, six pieces | 10 |
| Skill gadget | A slot converted into a gadget | 15 |
| Skill trap | A slot converted into a trap | 5 |
| Foul Wake's decoy | An enchantment on Foul Wake | 5, a judgement: the skill trap's and the Effigy's figure, for a 3 second decoy |

Those seven figures are judgements under the owner's delegation of unstated numbers, sized by how long each kind stands and how strong it is; `docs/DECISIONS.md` has the research. The skill gadget's 15 and the skill trap's 5 are their figures at level 1 of the skill in their slot: each level of that skill multiplies them by 0.9642, as it multiplies a skill's own reserve, and one already standing is re-priced when the skill levels (issue #2802). **The army cap is the pool itself** rather than a separate number, so the Ritualist's 150 holds five Common thralls, or three imps and four Common thralls, or one Herald thrall and two Common ones, and every point of maximum Fervour a tree grants is progress toward one more. **A thrall's reserve rises with the rarity of the creature taken**: Common 30, Elite 45, Legendary 60 and Herald 90, the row's figure times 1, 1.5, 2 and 3, before the level and the reductions below. The owner's ruling of 2026-11-24, "Reserve grows with rarity": "A thrall's Fervour reserve rises with its rarity, e.g. Common 30, Elite 45, Legendary 60, Herald 90. A Herald thrall takes most of your pool, so it is a choice between one monster and an army." The figures are the example's, a judgement recorded in `docs/DECISIONS.md`: each rung costs less than the power it adds, so a rarer thrall stays worth taking, and a Herald holds back 60% of a Ritualist's pool. **Every kind holds its reserve back from the moment it is taken or made, except the War gadgets**, which reserve nothing yet because the War classes are not being built; issue #1934 carries them. The Fervour a character can spend is its maximum less everything held back, and Fervour above that is cut at once and not returned. A new thrall, imp, minion, gadget or trap is refused, with nothing made and nothing destroyed, unless its reserve fits in the maximum beside what is already held. **One exception is a thrall taken, by Subjugate or by the Ritualist keystone Dominion**: when the pool has no room for it, the oldest minion or thrall the player holds is released, and the next oldest if that is not enough, until it fits, and the take happens (the owner's ruling of 2026-11-24, issue #2856, "Replace the oldest"). Oldest is whichever was summoned or taken earliest; a deployable machine is never released. A released follower leaves as it does when the player leaves the dungeon: it does not die, so nothing a death sets off answers it. When even releasing every minion and thrall would not make room, nothing is released and the take is refused. **Another is a trap placed by a character with the Saboteur keystone Overwhelming Presence**, since 2026-12-21: when the pool has no room for it, the oldest traps that reserve Fervour disappear until it fits, and the new trap deals 50% more damage. They do not go off, so nothing answers them. If all of them would not make enough room, none disappears and the trap is refused. The Saboteur keystones Precision Placement (one placed trap) and Calculated Chaos (a trap that reserves nothing and drains Fervour) have rules of their own, stated by their sentences. **That is the only limit on how many of a kind stand.** The owner ruled on 2026-11-20 that nothing which reserves the class resource has a count cap besides: "We shouldn't be putting arbitrary limits on any of those things that reserve the class resource, since that's limiting on its own". So a fourth imp stands beside three, a sixth trap beside five, and a second Warhound or Tyrant's Minion beside the first, each reserving its own, and nothing is destroyed to make room, except by a thrall's take and under Overwhelming Presence, above. Only the War gadgets keep their counts, under the no-War rule, until issue #1934. Moving a skill gadget holds nothing more, because the slot's press is how that one gadget is placed and moved, not a count. A lifetime is not a count either: a risen imp still lasts 20 seconds. Crowned takes 5 off every kind's figure, and then the percentages that reach the kind come off what is left, added into one figure first: The Swarm's "Your minions reserve 12% reduced Fervour", and the enchantments "Your minions reserve 15%-30% reduced Fervour", "Your deployables reserve 15%-30% reduced Fervour" and "Your traps reserve 5%-25% reduced Fervour", with "Your minions reserve 25%-65% increased Fervour" counting against them. A reserve is never below 1. The Ritualist keystone Hive Mind's "10 more fervour" is added to each follower's reserve after all of that (the owner's Ritualist tree edit of 2026-12-20). Those are what raised a count cap until the caps went, each sized to let a player hold about as many more as its old bonus did. The Fervour bar shows the held part at its right end, and it is drawn for any character holding a reserve, whether or not it has a generator. Issues #1160 and #2787 built this.

**A gadget that casts one of your skills casts it in a volley too.** When something has your gadgets fire at every enemy they can reach at once, such a gadget casts its skill at full damage at every enemy within that skill's reach, and each enemy takes the damage of one of those casts: the others pass it by. An enemy standing in patches of ground from several casts of one volley is damaged by one patch at a time, once a second. The traps one volley places share one record as well, so an enemy that one of them struck does not set off the others. Ruled by the coordinating session on 2026-12-21; `docs/DECISIONS.md` has the entry.

**The pool is one number.** It is the `class_resource` stat in `game/Data/ClassStats.csv`: 100 for every class, and 150 for the Ritualist. Passive nodes that increase maximum Fervour increase that one pool.

**A generator is a set of rates, and each rate is its own stat.** The Masochist's is three: Fervour gained per 1% of maximum health lost to damage, Fervour gained per 1% spent as an ability cost, and Fervour removed per 1% restored by healing. Three rather than one because the tree moves them separately — different nodes increase each of the first two, and two nodes reduce the third. Every rate is zero for every class until a tree's starting node grants it, which is what makes that node worth a point. **Damage the energy shield absorbs counts as health lost to damage**, at the same rate and still per 1% of maximum health, so a point of damage fills the same Fervour whether the shield or health takes it, and the rate and the nodes that raise it are unchanged. **Damage a barrier takes counts the same way.** A barrier is the temporary absorb, whatever gave it. The project owner approved it with the Masochist tree edit of 2026-12-21. **The energy shield recharging removes no Fervour**; only health restored does, as before. The project owner decided the first on 2026-11-24 ("the massochist doesn't gain fervour with damage to energy shield, and it should"), and the coordinating session ruled the rate and the recharge the same day; `docs/DECISIONS.md` has the entry, issue #2873.

**A rate is per percent of maximum health rather than per point of it.** A character with 500 health and one with 5000 both gain 10 Fervour from losing a tenth of themselves. Per point, more health would mean a slower bar, which is the opposite of what the class is for. Two of the six generators are built in code, the Masochist's and the Ritualist's; `docs/DECISIONS.md`, 2026-08-25 and 2026-09-09, records the shape and what the rest would need. The Ravager's is designed and not built, and so are the Bulwark's, the Berserker's and the Saboteur's, which is why the table below has six rows and the code has two. The Ravager's is the largest of the four left: it is the only one whose row states a decay rule, and nothing in the game decays Fervour yet.

**The generator's rates are not the only way Fervour arrives.** A rate is tied to health moving, and individual nodes may grant Fervour for something else entirely. Two examples: the Masochist's Bloodletting grants a flat amount per second while the character is at or below 50% health, from nothing having happened at all; and the first option of its 200 point capstone, The Last Drop, grants a flat amount for every skill cast while the character is below 20% health. Both are separate stats from the three rates and neither is part of any generator, which is why a node can add one without changing what a class's starting node grants.

The twelve generators designed so far, one per class, each granted by that class's starting node. The three Death classes' rows were added on 2026-11-24 with their trees, the Singularity's on 2026-12-21 and The Maw's and the Avatar of Madness' on 2026-12-22 with their own:

  

| Class | How it fills Fervour | What it adds about emptying |
| :-- | :-- | :-- |
| Bulwark (War) | Taking hits, blocking, and killing enemies | Fervour decays slowly out of combat |
| Berserker (War) | 1 per critical strike | Fervour decays at 10 per second after 3 seconds out of combat |
| Saboteur (War) | Placing a trap or gadget, and one of them dealing damage or triggering | Nothing. Fervour keeps its default of not decaying |
| Masochist (Demonic) | 1 per 1% of maximum health lost to damage, counting damage its energy shield absorbs as health lost, as well as damage a barrier takes, and 1 per 1% spent as an ability cost | Healing removes Fervour at the same rate, so health regeneration empties it. The energy shield recharging removes none |
| Ravager (Demonic) | 1 for each enemy an attack hits, and 1 per second for every enemy within 4 metres | Fervour decays at 5 per second after 3 seconds with no enemy within 4 metres, so losing contact empties it |
| Ritualist (Demonic) | 1 per second for each minion held, traps and gadgets not counted, and 5 when a minion, trap or gadget of theirs dies | Nothing. Fervour keeps its default of not decaying, which is what lets a thrall reserve it |
| Soul Collector (Death) | 1 for each enemy it kills, 3 for an Elite, 5 for a Legendary, 8 for a Herald and 15 for a Boss. Enemies its minions, gadgets and traps kill count as its kills, for its Fervour and for every node of its tree that asks about a kill | Fervour decays at 5 per second once 4 seconds have passed since its last kill, or 8 seconds after it kills an Elite or stronger creature, so a pause between kills empties it |
| Necromancer (Death) | 1 each time an enemy dies within 10 metres of it or to one of its minions | Nothing. Fervour keeps its default of not decaying, which is what lets its minions reserve it |
| Shadow (Death) | 10 for each enemy it kills, 25 for an Elite or stronger, and 2 for each critical strike | Fervour drains at 10 per second once 4 seconds have passed since its last kill, so a full bar means a run of quick kills |
| Singularity (Void) | 2 for each enemy it moves, at most once a second for each enemy, and 1 for each of its hits on a Boss. Its basic attack pulls each enemy it hits 1 metre toward it, at most once every 2 seconds for each enemy | Fervour decays at 5 per second after 4 seconds without either |
| The Maw (Void) | 4 for each enemy it eats, 8 for an Elite, 12 for a Legendary and 20 for a Herald, and 3 for each of its hits on a Boss, at most twice a second | Hunger takes 2 per second all the time in a dungeon, and nothing outside one |
| Avatar of Madness (Void) | 5 for each enemy it maddens or frightens, 1 for each blow between enemies, at most once a second for each enemy that strikes, and 1 for each of its hits on a Boss | An enemy's hit on it removes 5 Fervour, at most once a second |

  

**Nothing is called Resolve, Fury, Preparation or Anguish any more.** Those were the four resources this replaced. Every tree's starting node is now called Fervour, because they are four ways into one bar rather than four things. Keeping a name for the generator would put a word in front of the player that no bar bears, which is the confusion this change exists to remove.

  

**Two of the four buy their speed with an emptying rule, and one does not.** The Berserker fills fastest and empties fastest. The Saboteur fills only through setup and keeps what it has. That is the trade, and it is why the emptying rule sits on the generator rather than on Fervour itself.

  

**The Masochist is the only one whose emptying a player controls**, and that is deliberate. It has by far the largest health regeneration of the three Demonic classes, 37.6 per second against 2,526 maximum health, which is 1.49% per second, so a full pool of 100 empties in about 67 seconds standing still. Healing up and staying powerful are the same resource spent twice.

  

**A character carrying several generators fills faster than one carrying a single generator.** That is what multiclassing buys, and the point budget is what limits it: a character has 230 points and one tree alone holds 440, so a character spread across four trees has roughly 57 points in each. That reaches the early generators and not the deep spenders.

  

**It also empties by each generator's own rule, and a sentence about decay that names no class means all of them.** "Your Fervour does not decay", "Fervour decays 8% slower per point" and "Your Fervour starts to decay 1 second later per point" hold for the Ravager's decay, the Soul Collector's and the Shadow's after a kill, the Bulwark's and the Berserker's out of combat, the Singularity's, and The Maw's hunger alike, and so does what pays for Fervour lost to decay. A starting node's own sentence, and one that changes a class's own number, stay with that class. Decided on 2026-12-21, so that a player never has to find out by testing which decay a sentence means.

  

The node graphs are the twelve files `docs/<class>_Class_Tree_Final.json`: the three War, the three Demonic and the three Death classes, and the three of the Void's, the Singularity, The Maw and the Avatar of Madness. The other 12 class trees are not designed; issue #24 covers them.

  

**Neither of the two added on 2026-09-07 grants anything a machine can read yet.** Both are node text alone: the numbers behind a node are authored by hand in the design workbook's `Passive Effects` sheet, and no rows were written for either. Issue #1463 is that work. So the share of passive nodes that do something fell from 78 of 293 to 78 of 441 when they landed, which is a denominator moving rather than anything breaking.

  

### **Multiclassing**

Players with multiple damage types on their weapon can invest in multiple class trees simultaneously. All trees draw from the same shared point pool, so multiclassing means spreading investment thinner. The deep nodes and capstones in any single tree require focused investment to reach, creating genuine build tradeoffs.

**One class per damage type, chosen by the first point.** The first passive point spent in any of a damage type's three trees makes that tree the character's class for that damage type, and the other two refuse points. A respec that empties the tree frees the choice, and the next first point chooses again. A damage type gained later from a new weapon is chosen the same way. The passive tree screen shows the two classes not chosen dimmed, still open to be read, with the reason as a tool tip. Decided 2026-09-24; `docs/DECISIONS.md` has the rulings.

**And all trees draw from the same Fervour pool.** A character in several trees has several ways to fill it and several things to spend it on, which is what multiclassing buys beyond the passive nodes themselves. It is also why there is one bar rather than one per class: a two-handed weapon can roll 8 damage types and a character takes one class in each, so a character can be in 8 trees at once, and 8 separately-generating bars is not readable.

**Taking off the weapon that unlocked a tree does not refund the points spent in
it.** The points stay spent and everything that tree grants stops applying, until
an equipped weapon carries its damage type again. Nothing is lost and nothing is
returned.

This is what Path of Exile 2 does with Weapon Set Passive Points. The alternative
— refunding the points, as Path of Exile 1 does when a cluster jewel is
unsocketed — would make a weapon swap an unlimited free respec, and this design
already sells a class passive respec at the Trainer for a cost in days (Capital
Services, below).

So a character that spreads across two trees and then wears a weapon carrying one
damage type is carrying dead points. That is the cost of multiclassing rather
than a fault: the shared pool is what makes spreading thinner mean something.

  

## **Classes by Damage Type**

  

### **War**

| Class | Identity |
| :-: | :-: |
| Bulwark | The defensive anchor. Masters of block and armor. Can absorb punishment and retaliate with stored Fervour. Excels at being an immovable frontliner. |
| Berserker | Melee aggressor. Builds Fervour on crits, fires off devastating Berserking strikes at full Fervour. Two sub-identities: 2H/Wrath (heavy hits, AOE, execute) and DW/Frenzy (attack speed, hit volume, chaining). |
| Saboteur | Trap and gadget specialist. Lays proximity mines, deploys turrets and ballistas, and controls space through deployables. Evasion woven throughout the tree as a class-wide survival stat. Pairs with Dagger, Crossbow, and Spear. |

  

### **Demonic**

| Class | Identity |
| :-: | :-: |
| Ravager | Frontline aggressor embodying raw demonic power. Brutal melee combat style with devastating strength. |
| Ritualist | Summoner and manipulator of demonic forces. Commands demonic entities and can possess enemies to turn them against allies. |
| Masochist | Converts received damage into buffs and counterattacks. Uses HP instead of mana for abilities. |

  

### **Death**

| Class | Identity |
| :-: | :-: |
| Soul Collector | Siphons life essence from enemies, weakening foes while strengthening self. Channels stolen life force into stat enhancement and soul-based abilities. |
| Necromancer | Summons and commands the restless dead. Raises skeletal minions, spectral entities, and undead armies. |
| Shadow | Melds with darkness for unparalleled mobility. Can move through obstacles and traverse inaccessible areas. |

  

### **Pestilence**

| Class | Identity |
| :-: | :-: |
| Plague Lord | Harbinger of disease and decay. Commands dark magic and vile concoctions that spread sickness and weaken entire groups of enemies. |
| Virion | Close-quarters combatant with virulent poisons and rotting diseases. Stacks debuffs progressively on enemies to drain defenses and vitality. |
| Poison Master | Concocts potent toxins and brews deadly potions. Deploys poisonous projectiles, clouds, and venomous traps. |

  

### **Famine**

| Class | Identity |
| :-: | :-: |
| Vampire | High health leech sustain. Cannot use energy shields. Survives through aggressive life-stealing. |
| Energy Leech | Disrupts enemy spellcasting by draining mana reserves. Siphoned mana replenishes own pool, enabling devastating abilities. |
| Shield Breaker | Steals and dismantles enemy energy shields. Identifies and exploits defensive barrier weaknesses. |

  

### **Celestial**

| Class | Identity |
| :-: | :-: |
| Nephilim | Forsaken offspring of celestial beings and mortals. Excels at melee combat enhanced by powerful heavenly spells. |
| Zealous Inquisitor | Wields holy fire to cleanse corruption. Mid-range damage dealer that exposes enemy weaknesses and punishes prolonged fights. |
| Dawnbringer | Channels sun and stars for destruction and healing. High mobility hybrid alternating between offensive solar bursts and healing starlight. |

  

### **Chaos**

| Class | Identity |
| :-: | :-: |
| Agent of Chaos | Highly random damage and effects. Damage ranges from extremely low to extremely high. If multiclassing, secondary class perks also gain randomness. |
| Chaos Shaper | Shape-shifting adaptability. Assumes different forms based on weapon type, each with distinct strengths and weaknesses. |
| Discordant Trickster | Master of illusions and deception. Creates lifelike illusions to disorient foes, disrupt formations, and manipulate perception. |

  

### **Void**

| Class | Identity |
| :-: | :-: |
| Singularity | Manipulates gravity for area control. Creates gravitational anomalies that alter movement and positioning of enemies. |
| Avatar of Madness | Drives enemies mad and frightens them. Its enemies attack each other, and it is paid for each blow they land on one another. |
| The Maw | Eats enemies for Fervour, and dropped pieces of Legendary or better gear for Attribute points. The rarity of what it eats determines the reward. |

  

**The Maw eats an enemy within 3 metres when its hit kills it or leaves it below the eating limit, 15% of its health.** An eaten enemy dies, is the player's kill and drops its loot. Everything that raises the limit is added together, and it never goes above 50%. A Boss cannot be eaten, and neither can an enemy that takes no damage at that moment. Damage over time is not a hit, and a minion's blow is not the player's hit unless Conduit makes it count as theirs. The distance is measured from the character. An enemy behind an energy shield is eaten too, when a hit finds its health below the limit.

**What The Maw eats stays in its belly as a meal for 10 seconds, each meal with its own time, and there is room for 10.** A meal is digested when its time is over, or at once when a new one finds no room; the oldest goes first. The screen shows the number and when the next one is digested. A meal that is spat out is not digested. Digesting by itself gives nothing: nodes pay health, Fervour, damage and a short increase for each meal digested, other nodes make the character tougher and stronger for each meal held, and a third group pays while the belly is empty. What a meal deals, by Bile, Spit It Out or All of It, is not a hit, and an enemy it kills is the player's kill but is not eaten. Spit It Out and All of It choose only enemies the character can see. While the belly is empty, First Bite moves the character to each enemy it eats up to 12 metres away, but not through a wall, over a chasm or out of the ring of a 1 On 1. Dying empties the belly and digests nothing.

  

**The Maw's own rule and the Void Fist's Appetite add up.** Appetite kills one that a hit leaves below 10%, for 8 seconds. While a Maw's Appetite runs, it eats below 25%: the two shares are added. Otherwise Appetite would do nothing for the class that eats its enemies, except deal more damage to bosses. Neither kills a boss. The project owner accepted this with the skill's list on 2026-12-21. An enemy that another effect of a hit kills below a share of its own, as Swallow, Death Sentence and Reaper's Edge do, is eaten as well when it is within reach, because the hit killed it.

  

**Its other keystones and choices are other ways to eat, large prey, and defence.** An enemy is also eaten without a hit: while a skill pulls it (Long Tongue), when it dies within 5 metres (Carrion), where a Movement skill ends (Jaws First), where an area skill has struck (Mouth in the Ground), and when it strikes the character while it is weak enough (Eat the Hand). An enemy that cannot be eaten outright still feeds: each 5% of a Boss's maximum health is a piece that counts as an Elite eaten (Bite Through), and a full bar eats an Elite or stronger enemy whatever its health (Bite Off More). A meal can stop a large hit (Something in the Way); a hit stopped so, or by Eat the Hand, lays no stun, no shove and no harmful effect either. And half of a hit can be put off and forgotten by eating (Swallowed Pain).

**The Maw also eats gear, for ever.** Each piece of Legendary or better gear that drops has a 1.5% chance to be eaten before it reaches the floor, 4% with both nodes that raise it (Particular Taste and Taste for Gold). It gives points in one random attribute: a Legendary piece 1, a Mythical 2, an Ascendant 3 and a Cataclysmic 4. The screen names the piece and the attribute. What a creature, a reward or the last boss's hoard drops can be eaten; what a player puts down cannot, and neither can what a floor lays out again when a saved walk is taken up. The points count only while The Maw is the character's Void class, but they are never lost: a reset of the attributes does not touch them, and the character sheet shows them apart from those spent.

  

## **Character Stats and Attributes**

### **Power Score**

A player's Power Score combines level, gear quality, gear level, gem quality, socket count, and resistances into a single comparable number, on the same scale as the Enemy Score in section X. Dungeons within a close power range provide average exp and loot. Dungeons below the threshold provide less. Dungeons above provide more.

**The close range is measured in tier widths, and where the cut below it begins depends on the difficulty tier.** A kill's experience, loot quantity and gold multiplier are paid in full while the dungeon's Dungeon Score is anywhere from a quarter of a tier width above the player's Power Score to the tier's start below it. A dungeon further above pays up to 25% more; one further below cuts the experience to 5% and the loot to 25% over one more tier width (issue #2824, ruled 2026-11-22). **The cut begins when the player is 1.4 tier widths above the dungeon at tier 1, 1.3 at tier 2, 1.1 at tier 3, 1.0 at tier 4, 0.9 at tiers 5 and 6, and 0.8 at tiers 7 and 8**, decided by the project owner on 2026-11-24 (issue #2853), choosing "Per-tier start (Recommended)", in place of 0.6 at every tier. The experience curve's character, at its tier-end level in its tier's reference gear, sits up to 1.22 tier widths above the shallowest dungeon tier 1 spawns, and 0.6 cut a normally levelled player in its own tier, which a dungeon's timer forces the player to clear. Each start is where that character sits plus a tenth, rounded up to a tenth; a character finished in the tier above is still cut to 5% of its experience in this tier's average dungeon (15% at tier 6).

  

Power Score = (Level Weight × Character Level) + (Gear Weight × Σ over equipped pieces of Rarity × (1 + Upgrade Factor × Gear Level)) + (Gem Weight × Σ over filled sockets of Gem Rarity) + (Resistance Weight × Σ over the eight resistances of Resistance Percent)

  

| Weight | Value | As a player reads it |
| :-: | :-: | :-- |
| Level Weight | 10 | 10 points a level |
| Gear Weight | 2 | 2 points a rarity step of a piece at +0 |
| Upgrade Factor | 1 | each upgrade level adds the piece's +0 worth again: 2 more points a rarity step |
| Gem Weight | 5 | 5 points a rarity step of a socketed gem |
| Resistance Weight | 1 | 1 point a resistance percent, up to 70 |

  

**The five weights are plain numbers, chosen so a player can add the score up.** Decided by the project owner on 2026-11-24 (#2853), "Adopt, and look at drop supply (Recommended)", after asking why a level was worth 6.3 points: "It would make sense as 1, 2, 5, 10, 25, 50, 100, but 6.3 makes no sense at all." So a gear piece scores 2 × its rarity × (1 + its gear level), a gem 5 × its rarity, and a level 10. Until then the five were derived from chosen shares and the tier 1 and tier 8 anchors, and were 6.3270, 6.2330, 0.2525, 5.2725 and 1.1298.

  

| Piece | Power Score |
| :-- | :-: |
| Everyday +0 | 2 |
| Masterful +0, the best a tier 1 drop can be | 8 |
| Everyday +3, the tier 1 reference character's | 8 |
| Legendary +4, at its gate | 50 |
| Mythical +6, at its gate | 84 |
| Cataclysmic +10 | 176 |

  

A fresh Masterful drop counts the same as the tier 1 reference's Everyday +3, which is the lowest a rarity step can be worth without wearing the rarer piece ever lowering the score.

  

The character sheet shows the score on its status line and, on hover, each of the four terms beside the weight it comes from, so a player can see where every point came from: "From level: 60 (10 a level)" for a level 6 character.

  

Rarity is 1 for Everyday through 8 for Cataclysmic, the same eight tiers used for both gear and gems. Gear Level is the +1 to +10 upgrade level from section VI. Gem quality and gem level are the same axis; a gem has one position on the eight-tier rarity scale. Gear has two independent axes, its rarity and its upgrade level.

  

Four rules follow from the formula:

  

  - **Socket count has no weight of its own.** It is the number of terms in the gem sum, so filling a socket is what a socket contributes.
  - **Gear upgrade level multiplies gear rarity rather than adding to it.** A +10 Cataclysmic piece is worth 11 times the same piece at +0, and eight times what a +10 Everyday piece is worth. This is the only place two inputs multiply, and it is what makes the power curve rise faster than the difficulty tier. The tier anchors grow sixteen-fold from tier 1 to tier 8, so most of the tier 8 score has to come from terms where two rising things multiply; with upgrade level added rather than multiplied, every set of plain weights near the anchors puts about 60% of the tier 8 score on gems.
  - **What the hands hold counts as one equipped piece**, whatever the loadout, the same way every loadout gives the same six sockets. A two-handed weapon, two one-handed weapons and a single one-handed weapon all count once. No loadout may be worth free Power Score.
  - **Resistance above the 70% cap adds no Power Score.** Over-capping remains legal and useful, because enemy penetration reduces effective resistance, but it is headroom against penetration rather than power.

  

Eighteen equipped pieces carry a rarity and an upgrade level: seven armor pieces, eight rings, the necklace, the relic, and the weapon. The four potion slots are consumables rather than gear and contribute through their sockets only.

  

At level 100 with eighteen Cataclysmic pieces at +10, forty-five Cataclysmic gems and all eight resistances capped, the four terms contribute 15% from level, 49% from gear, 28% from gems and 9% from resistances. **The shares fall out of the weights rather than being chosen.** Until 2026-11-24 they were the input, 10%, 50%, 30% and 10%, and the weights were solved from them. The finished tier 1 character draws 33% from level, 40% from gear, 8% from gems and 19% from resistances, against 20%, 51%, 8% and 21% before: the owner's direction was more of the score from level and less from gear.

  

### **Expected Character by Tier**

Power Score is checked against the tier ranges in section XII using the reference character below, which is the **ceiling** at the end of each difficulty tier: the best gear that tier can produce, fully upgraded, with every socket filled. It is a calibration reference, not a requirement. Actual leveling is player-driven, because one player may clear a hundred dungeons in a tier where another clears forty.

  

**A real character sits below the anchor, and that is intended.** At tier 8 the reference character is Cataclysmic on all eighteen pieces, so it carries 72 enchantments and, since the owner's ruling of 2026-12-09 that enchantments have slots of their own, 72 regular affixes beside them. A character still finding its gear is Masterful or Legendary on some pieces and scores less. Measured against the tier 8 anchor of 6,327:

  

| Gear on every piece at tier 8 | Power Score | Against the anchor |
| :-- | :-: | :-: |
| Cataclysmic | 6,528 | 103% |
| Ascendant | 6,132 | 97% |
| Mythical | 5,736 | 91% |
| Legendary | 5,340 | 84% |
| Masterful | 4,944 | 78% |
| A mix of 4 Cataclysmic, 4 Ascendant, 5 Mythical and 5 Legendary | 5,890 | 93% |

  

So chasing Cataclysmic gear is what pushes a character toward the maximum Power Score, and the anchors describe that ceiling rather than a typical build. **This matters when reading any statement about what a tier 8 character has.** The affix values in section VI were fitted against 72 regular affix slots, which is a full set of Masterful gear. The tier 8 reference character, at the anchor, has all 72 as well since 2026-12-09; until then it had none of them. The Power Score scores rarity steps and upgrades rather than contents, so the figures above did not move.

  

| Tier | Level | Gear Rarity | Gear Level | Gems Filled | Each Resistance | Power Score | The tier's anchor |
| :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: |
| T1 | 12 | Everyday | +3 | 6 | 8.8% | 364 | 385 (-5.5%) |
| T2 | 25 | Quality | +4 | 11 | 17.5% | 860 | 883 (-2.6%) |
| T3 | 38 | Superb | +5 | 17 | 26.2% | 1,493 | 1,508 (-1.0%) |
| T4 | 50 | Masterful | +6 | 22 | 35.0% | 2,228 | 2,225 (+0.1%) |
| T5 | 62 | Legendary | +7 | 28 | 43.8% | 3,110 | 3,078 (+1.0%) |
| T6 | 75 | Mythical | +8 | 34 | 52.5% | 4,134 | 4,057 (+1.9%) |
| T7 | 88 | Ascendant | +9 | 39 | 61.2% | 5,255 | 5,120 (+2.6%) |
| T8 | 100 | Cataclysmic | +10 | 45 | 70.0% | 6,528 | 6,327 (+3.2%) |

  

The reference character wears gear and gems of the tier's own rarity, Everyday at tier 1 through Cataclysmic at tier 8, as the table shows. A drop can reach one rarity above the difficulty tier at full weight, because there are eight of each and because the best upgrade stone that can drop is capped by the current difficulty tier, but the calibration ceiling does not count that rung. The one-above is the same rule the affix tier gate uses, and section VII gives the reason and the tier-by-tier table; what a drop is *likely* to be also moves with the tier, and section VII covers that too. Gear level is tier + 2 capped at +10, which clears every rarity gate in section VI and reaches exactly +10 at tier 8. Decided by the project owner on 2026-10-29 (#1425): the table is right.

  

**This reference character lands near every anchor rather than on it**, from 364 against 385 at tier 1 (-5.5%) to 6,528 against 6,327 at tier 8 (+3.2%), as the table shows. The weights are chosen plain numbers rather than solved from the anchors, so nothing pins a tier exactly; the owner ruled on that band on 2026-11-24 (#2853). The anchors themselves did not move: they are the Enemy Score model's tier ranges in section XII. Until 2026-11-24 the weights were solved from the tier 1 and tier 8 anchors, the reference character scored 6,327 at tier 8 and 384 at tier 1, and the six tiers between landed exactly on theirs, because on 2026-08-05 those six anchors were reset to what that formula predicted (issue #7).

  

### **Attributes**

Players gain 1 attribute point per level. Attributes are spread across eight categories:

  

| Attribute | Stats | Per Point |
| :-: | :-: | :-: |
| Agility | Move Speed / Evasion | +2% increased move speed / +0.5% increased evasion |
| Ferocity | Crit Chance / Crit Multiplier | +0.5% increased crit chance / +5% increased crit multiplier |
| Constitution | Armor / Block Chance | +2% increased armor / +1% increased block chance |
| Vitality | Max HP / HP Regen | +2% increased HP / +1% increased HP regeneration |
| Mind | Max Mana / Mana Regen | +2% increased mana / +1% increased mana regeneration |
| Spirit | Energy Shield / Shield Regen | +2% increased energy shield / +1% increased shield regeneration |
| Efficacy | CDR / AOE / DoT Frequency | +1% increased cooldown reduction / +2% increased AOE / +1% increased DoT frequency |
| Luck | Magic Find / Loot Quantity | +0.01% increased magic find / +1% increased loot quantity |

**Every figure in this table is an increase, and an increase does nothing to a stat the character has none of.** A point
multiplies what the class, the weapon and items already give, added to the items' own increases; it never supplies a
stat by itself. No class has a base of evasion, block chance, cooldown reduction or magic find, only the Ritualist has
energy shield, and the Ritualist has no armour, so those parts of Agility, Constitution, Efficacy, Luck and Spirit do
nothing until an item adds a flat amount of the stat. Holding a weapon gives a critical strike chance of 5%, which
Ferocity raises. The project owner ruled on 2026-11-21, choosing "Keep it, just explain it" over flat amounts where a
stat has no base and over a small base of every stat for every class: the attributes stay as they are, and hovering an attribute on the character sheet says plainly which parts do nothing until an item adds the stat
(issue #2815). Whether Luck's "+0.01% magic find" was meant as a flat amount is issue #2816.

  

### **How an Attribute Rounds**

**An attribute is always a whole number of points, rounded to the nearest.** A half rounds up: 36.5 becomes 37.

  

Points come from levelling, from the Maw, and from gear. The gear source is a percentage increase rather than a grant of points — see "What Affixes Do Not Grant" — and a percentage of a whole number is usually not one. A character with 33 Spirit wearing a top-tier +12% Spirit affix reaches 36.96.

  

| Points before rounding | Attribute |
| :-- | :-: |
| 36.96 | 37 |
| 36.5 | 37 |
| 36.4 | 36 |
| 4.48 | 4 |

  

**The rounded number is the only number.** It is not a display convenience laid over a fractional value the calculations keep using. There is one value, it is whole, and the character screen and every stat it drives read the same one.

  

**That is the reason for the rule.** Players of this genre check the arithmetic. A character screen reading 37 Spirit while the maths uses 36.96 means a player works out what 37 Spirit should give, is handed something else, and reports it as a bug. Rounding the value itself removes the disagreement rather than hiding it.

  

**Flooring was considered and rejected.** Rounding down never grants more than was earned, but it takes +12% of 4 Spirit from 4.48 back to 4, so an affix on a lightly invested attribute would be worth exactly nothing. The affix is a percentage so that it is *weak* when spread thin; being worth zero below a threshold is a different thing and reads as broken rather than as a trade-off.

  

**Keeping the fraction was also considered and rejected**, for the reason above: it is the arrangement in which the screen and the maths can disagree.

  

### **The Character Sheet**

**C opens and closes it, in both control schemes**, where Path of Exile, Last Epoch and Diablo IV put the character screen. The project owner ruled this on 2026-11-19; C opened the character creator until then, and the creator now has no key, because new characters are made from the front end's New character screen.

A character has 46 stats, grouped the way the gameplay tag list groups its Stat tags.

  

| Group | Stats |
| :-: | :-- |
| Resource | Maximum Health, Maximum Mana, Maximum Energy Shield, Class Resource |
| Recovery | Health Regeneration, Mana Regeneration, Energy Shield Regeneration, Life Leech, Mana Leech, Energy Shield Leech |
| Defence | Armor, Evasion, Block Chance, Damage Reduction, Retaliation, Crowd Control Resistance, and the eight Resistances |
| Offence | Critical Strike Chance, Critical Strike Multiplier, Attack Speed, Area of Effect, Damage over Time, Damage over Time Frequency, Damage over Time Duration, Penetration, Armor Penetration, Spell Damage, and the eight Damage Against a Type figures |
| Utility | Movement Speed, Cooldown Reduction, Magic Find, Loot Quantity |

  

**Penetration and Armor Penetration are two stats, not one.** Penetration cuts into a target's resistance and Armor Penetration cuts into its armor, and the enchantment tables have always treated them as separate: "Your skills ignore 10%-25% of enemy resistances" against "Your skills ignore 10%-25% of enemy armor". They are also applied at different steps of the Damage Calculation, armor at step 3 and resistance at step 4. **Armor Penetration was added to the sheet on 2026-08-16** and had no line before that, so the three enchantments granting it had nowhere to land.

**A piercing weapon's 20% adds to whatever the sheet holds rather than replacing it.** That figure belongs to the blow rather than to the character, which is why it is not a stat: it depends on what is in the character's hand at the moment of the hit.

  

**Hovering a stat says where it comes from**: its base, every item, gem, enchantment, attribute, passive, running skill, dungeon rule and empire upgrade tree line that is counted in it, each with its amount, and the sum. An upgraded item's line also says what that item would give at +0. What the figure leaves out, because it is for certain skills or for certain moments, is listed apart. The empire upgrade tree raises a character only inside a dungeon, and the text says so on each stat the tree can raise.

  

**One line more stands at the end of the Offence group: attack damage.** It is the weapon's and not the character's, so it is not one of the 46, and it is shown because a weapon's upgrades raise it. It is one figure for both hands, and every skill deals a percentage of it, whichever weapon the skill comes from: two weapons' damage is summed, as Dual Wielding sets out.

  

The tag list also has entries for defence against melee, ranged and spell damage. Those are **scopes that modifiers target**, not separate lines on the sheet. An enchantment reading "you cannot evade or block melee attacks" targets a scope; it does not describe a stat a character has.

  

### **Where Each Stat's Base Comes From**

Attributes only scale. A stat therefore needs a base value before any attribute can do anything with it, and that base comes from one of three places.

  

| Source | Stats |
| :-: | :-- |
| The class | Vitals, recovery, defences, resistances, movement speed, area of effect, and the three damage over time stats |
| The equipped weapon | Attack speed; attack damage, which has a line beside the 46; and off this sheet, attack range |
| The skill being used | Critical strike chance, and off this sheet, the base cooldown, projectile count and duration |

  

**A class does not need a base above zero for every stat.** It needs one for every stat it wants its attributes to scale. A class with no base evasion gains no evasion from Agility, and that is the system working rather than failing — it is how a class declines to care about a stat.

  

**Critical strike chance belongs to the skill, not the character.** Each skill carries its own base chance, and the character's gear and attributes scale it. A character has no critical strike chance in the abstract.

  

**Area of effect and the three damage over time stats belong to the character, not the skill.** They are percentages of whatever the skill or the effect itself does, so their baseline is 100% rather than zero. A class naturally better at any of them starts above 100.

  

**The three damage over time stats are Damage over Time, Damage over Time Frequency and Damage over Time Duration.** They are the three numbers every damage over time effect has — how much one tick deals, how often it ticks, and how long it runs — and they are separate stats because all three multiply. One set is shared by every damage over time effect rather than each ailment having its own three; see "Applying Damage Over Time and Other Effects".

  

**Loot quantity has a baseline of 100% for the same reason.** It is a percentage of whatever the dungeon would otherwise drop, so 100 means unchanged and a character with no bonuses sits there. Every source of loot quantity is an increase — the Luck attribute, the Increased Loot Quantity affix, the hybrid affix pairing it with magic find, and several Explorer branch nodes on the empire tree — and an increase applied to a baseline of zero is zero, so a baseline of 100 is what makes any of them do anything.

  

**Magic find is not the same shape, and its baseline is zero.** It is an added percentage rather than a percentage of something, and it has a flat source: the Flat Magic Find affix. That is the base the Luck attribute then scales.

  

**The stat is called Magic Find, and it has only that name.** It raises the chance that a drop is a higher gear rarity. Gems, affixes, city upgrades, dungeon modifiers and the Luck attribute all feed the same number, and one name is what lets a player add them up. Two other names for it were in use in the shipped tables until 2026-08-05; `docs/DECISIONS.md` records which, and why this one was kept.

  

**Gear rarity and enemy rarity are different things and keep the word "rarity".** Gear rarity is the eight-tier ladder from Everyday to Cataclysmic; enemy rarity is the Common to Cataclysm Boss ladder in section X. Magic find shifts the first of those; it is not one of them.

  

**Movement speed is measured in metres per second.** A tank sits at roughly 3. Agility scales that value, so a tank with points invested moves at 3 × (1 + increases).



**Using a skill slows your movement speed by 30% while the use lasts.** The project owner ruled it on 2026-12-06: "Also, let's adjust the movespeed penalty while attacking to a 30% penalty instead of 50". At 5.92 m/s that is 4.14 m/s. Earlier the same day the owner had chosen 50% less, "2.96 m/s at your speed. Backing away while attacking loses ground to most monsters but you can still reposition." It is a final multiplier, applied after every movement speed increase and every other slow, so an increase still counts under it. An attack, a curse or a projectile skill pressed on the basic attack, Heavy, Special or Ultimate slot slows: a strike for its whole swing, a projectile skill until its last shot leaves (a rack such as Restless Spirits until its last throw), and a channelled or held skill for as long as it runs. Attack speed shortens a swing and so shortens the slow. Auras, supports and movement skills never slow, and nor does a minion acting. **A gadget, a summon and a self buff never slow either, not even for their swing**: the owner, 2026-12-06, "Yes, none of them slow (Recommended)" (issue #3197). Until then they slowed for their swing only. **Nor does a skill that places or leaves a trap**, by the owner's approval of the Saboteur page on 2026-12-21, so one rule holds for every trap. Until then six of them slowed: Gut Wire, Impaler, Bolt Trap, Proximity Mine, Snare Line and Artillery Barrage. **Pressing a movement skill ends the slow** and the skill in use keeps running ("Pressing a dash/leap ends the slow; the lasting skill keeps running. Boss warnings stay sized for full speed."). **The Ravager keystone Unstoppable removes it** while an enemy is within 4 metres ("Reads the keystone literally; it becomes a strong melee mobility keystone."); an immunity to Slow does not, because that immunity is about the debuff and this is the cost of acting. Minions, the Demonic Guide, the Reaper and anything else that keeps pace with the player follow its speed without the slow. `docs/DECISIONS.md` has the research.

  

### **Leech**

There are three leech stats, and all three work the same way. Life leech fills health, mana leech fills mana, energy shield leech fills the energy shield.

  

**Leech is a percentage of the damage actually dealt.** A character with 3% life leech who lands a hit for 400 damage leeches 12 health. It is the damage the target really took, after its resistances, armour and block, not the damage the attack would have done to nothing.

  

**Overkill does not count.** An enemy with 25 health left, hit for 400, contributes 25 to the leech calculation and not 400. Without this rule the last hit on every trash enemy is the largest heal in the game, which rewards overkilling rather than fighting.

  

**Leech arrives over 3 seconds, not instantly.** The amount is worked out on the hit and then paid out across the next 3 seconds. Instant leech makes a character that is winning unkillable and does nothing for one that is losing, because the recovery arrives only as fast as the damage does. Spreading it means a burst of damage is not a burst of health, and it is what makes leech a sustain stat rather than a second health pool.

  

**Leech from several hits runs at the same time.** Each hit starts its own 3-second payout. A character hitting continuously therefore reaches a steady state of roughly three hits' worth of leech in flight.

  

**A health debt comes out of health the same way, over 5 seconds, and it is the same rule with the sign reversed.** Several Masochist nodes let part of a skill's health cost be owed rather than paid at the moment of the cast; what is owed is then taken as a drain rather than in one hit. The reason is the one above read backwards: a lump taken three seconds after a cast arrives detached from anything the player pressed, so it reads as damage from nowhere, and a player cannot react to a number that has already been subtracted. A drain is visible while it happens and can be healed against, outrun, or answered by killing something. Decided by the project owner on 2026-08-31. Issue #1120.

**With the Masochist's Deficit, health owed counts as missing for everything that asks how low health is.** That includes other trees, enchantments and what works against the player. At 70% health and 25% owed the character counts as being at 45%. Costs, healing, the damage a blow does and The Reckoning's own comparison go on reading the health that is there. Owing more can carry the character below a line of health; paying what is owed crosses none, because health and debt fall together. The project owner approved it on 2026-12-21; `docs/DECISIONS.md` has the entry.

  

**The Reckoning's debt bleeds the character out instead of killing it outright.** That keystone never takes health for a cost at all, so its debt accumulates until it passes what health the character has left; at that point health drains at the debt divided by 5 per second. The debt itself is not paid off by that draining — the keystone says it "is cleared only by killing an enemy" and that is still true — so the character dies unless it gets a kill, heals past the debt, or is rescued by a node watching a low-health threshold. It dies in less than 5 seconds, and sooner the deeper in debt it is, because its health runs out before the span does.

  

**Both periods are tuning values and are expected to move.** Three seconds for leech and five for a debt are starting points chosen by eye, not figures derived from anything. `docs/DECISIONS.md` records what each is for.

  

| Rule | Value |
| :-- | :-- |
| What is leeched | A percentage of damage actually dealt |
| Damage counted | After the target's mitigation, capped at the target's remaining health |
| Payout period | 3 seconds from the hit |
| Concurrent payouts | Unlimited; each hit pays out separately |

  

**Both numbers are a starting point and expected to move.** The 3-second period and the affix values are tuned against real play; see the affix pool section for the values gear supplies.

  

**Where this shape comes from.** Last Epoch pays leech out over a fixed 3-second period and excludes overkill damage, which is the model above. Path of Exile instead caps each leech instance at 10% of maximum life and the total recovery rate at 20% of maximum life per second. Both exist to stop leech being instant. The simpler of the two was taken because this design already prefers one readable rule over a system of caps, in the same way an enemy carries one stack of an effect rather than many.

  

### **Retaliation**

Retaliation deals damage back to whatever lands a hit on the character. Only the Masochist starts with any; the other two classes are at zero, and gear is every other character's only source.



**It is a share of the hit, not a flat amount.** A character with 15% retaliation who is struck for 400 sends back 60. It is measured against the damage the blow was worth before the character's own armour, resistance and reductions took anything off it, so a well-defended character retaliates for as much as a poorly defended one struck by the same blow.



**It was a flat amount until 2026-09-03 and could not matter.** The Masochist carried a bare 158 and the affix added 9.5 a piece, against enemies whose health runs from 3,238 to 40,048 at difficulty tier 8. A character wearing the affix on every piece that takes it reached 291 returned per blow, which is 137 blows taken to kill one Boss and twenty-one times that character's own health pool. A flat number cannot follow enemy health upwards; a share of the blow does.



**It answers a hit, not a tick.** A direct attack provokes it, melee or ranged alike, and a damage over time effect does not. A burn ticking once a second against a retaliating target would otherwise be a second and silent source of damage.



**Only a hit that got through provokes it.** A hit that was evaded, or that armour and resistance stopped completely, sends nothing back. What the target's energy shield or mana absorbed still counts, because the target still took it.



**What comes back is damage, and every increase to the character's damage reaches it.** It is worked out from the blow and then scaled by the same increases an ordinary attack gets, and the enemy's armour, resistance, evasion and block apply to it exactly as they apply to anything else. That is what makes retaliation worth building for rather than a number that stands still.

**One enchantment is the exception.** A character wearing "Retaliation damage cannot be reduced or mitigated by the attacker" pays its retaliation past whatever of the attacker's would lower it: evasion, block, armour, a resistance above nought, damage reduction, and a net reduction in the damage the attacker takes. The enchantment never lowers a payment: a resistance below nought and a net increase in the damage the attacker takes still raise it. The attacker's temporary absorb and energy shield still take it, and a creature that takes no damage still takes none. Ruled 2026-10-12; `docs/DECISIONS.md` has the entry.



**But it is still not itself a hit.** It cannot critically strike, cannot apply an ailment, does not carry the weapon's sub-type, and cannot itself be retaliated against. That last part is load-bearing rather than tidy: without it, two characters who both retaliate would reflect at one another without end.

**One keystone is the exception.** With the Masochist's Reciprocity, "Your retaliation can critically strike and applies your ailments, as your own hits do." It rolls the character's own critical strike chance and ailment chances, and whatever raises or limits the chance rolls of the character's hits does the same to it. The rest holds: it carries no weapon sub-type, leeches nothing by itself, and cannot be retaliated against. The project owner approved it on 2026-12-21.

**Without that keystone its own payment rolls no ailment; a row that acts on the retaliation event may apply one**, as the enchantment "Your retaliation damage also applies a bleed stack to the attacker" does (built 2026-10-01, `apply_status` Bleed on `retaliation_dealt`). The project owner accepted this reading on 2026-11-24 with the War trees' rulings pass (R7), which `docs/DECISIONS.md` records.



**A minion's blow provokes it, and the minion takes it.** Retaliation is paid back to whoever dealt the blow, and a minion deals its own blow rather than dealing it in its summoner's name, so the creature that swung takes what comes back and a summoner standing well away from the fight takes nothing. That a minion takes neither its summoner's critical strikes, penetration, weapon sub-type nor leech is the same rule read the other way: those four do not reach a minion's blow, and what a minion's blow provokes does not reach the summoner.



**It reaches one target, and one Masochist capstone option widens that.** Reprisal Wave, the second option of The First Vow, reads "Your retaliation damage strikes every enemy within 4 metres, not only the one that hit you." The sphere is centred on the retaliating character. Whatever landed the hit is struck whether or not it is inside that sphere, which is what the word "only" settles: a ranged attacker twenty metres away still takes retaliation exactly as it did before the option existed. Each enemy struck takes the whole amount rather than a share of it. Splitting it would leave the total unchanged and make the option worth nothing, which is true whether retaliation is a flat amount or a share of the blow. Nothing struck by the wave is struck by a hit, so a bystander that also retaliates sends nothing back.



**It leeches nothing, and one Masochist capstone option changes that too.** Feeding Wound, the second option of The Second Vow, reads "Your life leech applies to your retaliation damage as well as to your attacks." Leech is worked out where a hit lands, and retaliation deliberately does not hit, so retaliation leeches nothing for every other character in the game. The option is an exception bought with a capstone choice rather than a correction of an oversight: of the two games this section already takes rules from, Path of Exile's reflected damage does not trigger on-hit effects and Last Epoch's bypasses the damage calculation entirely, so neither leeches from it. Diablo IV's Thorns was not checked on this point. Life leech only; mana leech and energy shield leech stay on attacks alone. The amount counted is what the targets actually lost, so the overkill rule in the Leech section above holds here as well, and a character holding both options leeches from every enemy the wave struck.



**It is uncapped, and that is safe because it deals damage rather than preventing any.** No quantity of it makes anything immune to anything.



**Where this shape comes from.** All three games in the genre agree on the parts that matter. Path of Exile computes reflected damage from what the target actually took after mitigation, and its reflected damage cannot critically strike, cannot cause ailments and does not trigger on-hit effects. Diablo IV's Thorns is a flat value that fires on any direct attack, melee or ranged, and never on damage over time. Last Epoch's reflected damage does not hit at all: it reduces health directly, bypassing the damage calculation. The flat amount is Diablo IV's, the exclusion from damage over time is shared by all three, and the "does not hit" rule is Last Epoch's. `docs/DECISIONS.md` records the sources.



### **Increases Are Scoped by Tag**

Every skill carries gameplay tags, which is how the game knows which enchantments and effects apply to it. The character holds all of its own increases, and an increase reaches a skill when the tags match.

  

An item granting increased area of effect is not a property of any one skill. The character holds it, and it applies to every skill tagged for area of effect. Area of effect enlarges every skill with the area tag. It also enlarges every circle or cone in which another skill, or an enchantment, does something to everyone at once, whether it harms enemies or helps your side. It makes lines wider, never longer. A weapon's swing of less than a full circle is the weapon's reach: attack range makes it longer, and area of effect does not, unless the skill has the area tag. A distance stays as written when it only says whom a skill picks or counts, what sets something off, or how far something goes. So does an area that belongs to no single skill. What grows with area of effect does not also grow with attack range.

  

Matching is hierarchical, following the tag names. A modifier requiring `Type.AOE` applies to a skill tagged `Type.AOE.PointBlank`. A modifier requiring `Scope.Global` applies to everything. A modifier requiring several tags needs all of them.

  

| Skill | Area of Effect | Its Tags |
| :-: | :-: | :-- |
| Smoke Bomb | 140% | Item.Weapon.Dagger, Type.AOE.PointBlank |
| Thrust | 100% | Item.Weapon.Spear, Type.Strike |

  

Both characters wear the same item, granting +40% area of effect restricted to `Type.AOE`. It reaches the first skill and not the second. The character holds the increase either way.

  

### **Class Stat Lines**

A class supplies a level 1 base and a per-level gain for each stat it wants to scale. Across 24 classes and the 33 stats a class supplies — every stat but attack speed, which comes from the weapon, and critical strike chance, which comes from the skill — that is 1,584 numbers, so every class starts from a shared default stat line and overrides only the stats that express its identity. A class may override any stat; the default is a starting point, not a floor.

  

Per-level scaling is linear. Whether it should stay linear is not settled and will be decided by testing rather than argument.

  

**A class is defined as much by what it refuses as by what it takes.** The Berserker tree has almost no armor and no evasion at all. The Saboteur has no armor, no critical strike investment and no leech. Leaving a stat at the default is how a class declines to care about it, and it is what makes classes feel different before a single point is spent.

  

### **The Three Demonic Class Stat Lines**

These are the three classes the vertical slice needs, because a damage type unlocks all three of its class trees. Values are at level 100 with no gear and no attribute points spent. Only the stats any of the three overrides are listed; the remaining 19 are identical across all three.

  

| Stat | Ravager | Ritualist | Masochist |
| :-- | :-: | :-: | :-: |
| Maximum Health | 2,110 | 1,060 | 2,526 |
| Maximum Mana | 436 | 1,278 | 644 |
| Maximum Energy Shield | 0 | 832 | 0 |
| Health Regeneration | 15.8 | 15.8 | 37.6 |
| Mana Regeneration | 10.9 | 26.8 | 10.9 |
| Armor | 371 | 0 | 55 |
| Evasion | 0 | 0 | 0 |
| Damage Reduction | 8% | 0 | 0 |
| Retaliation | 0 | 0 | 15.8% |
| Life Leech | 3% | 0 | 0 |
| Movement Speed | 4.6 | 3.5 | 4.0 |
| Spell Damage | 0 | 158 | 0 |
| Crowd Control Resistance | 19.9 | 0 | 29.8 |
| Class Resource | 100 | 150 | 100 |

  

**Ravager.** A frontline aggressor that is hard to stop rather than one that hits hardest. Where the Berserker is a shock troop, the Ravager is the consistent fighter: the most armor of the three, flat damage reduction, enough leech to hold a line, crowd control resistance, and the fastest movement so it is always in contact. It takes no evasion and no energy shield. A frontline aggressor that cannot close is not one, which is why movement speed matters as much as armor here.

  

**Ritualist.** The caster of the three and the only one of them with an energy shield. The Saboteur deploys objects that sit where they are put; the Ritualist commands things that were alive, and in the case of possession, things that still belong to the enemy. Frailest health, largest mana pool, the only meaningful mana regeneration, slowest on foot, no armor and no evasion. It survives at range and behind what it summons rather than by being hard to hit. Its health is low deliberately: attributes, gear and multiclassing all scale it.

  

**Masochist.** The largest health pool and by far the largest regeneration, because for this class health regeneration is resource regeneration — a Masochist that cannot regain health cannot act. It takes retaliation and low armor, and refuses evasion and energy shield: evading is missing out, and a shield absorbs the damage the class needs to convert.

  

The Masochist keeps a normal mana pool. "Uses HP instead of mana" is delivered by a keystone or capstone in its passive tree that converts all mana into added health, so the conversion is a build choice rather than a starting condition.

  

**A zero in this table is a starting value, not a gate.** A class with 0 base Maximum Energy Shield can still be given one by gear, and the Stat Calculation rules below say so: health, mana and energy shield each come from the class's base value, its per-level scaling, and flat values from gear. A Vestment body armour grants 120 maximum energy shield as an implicit and the flat maximum energy shield affix reaches 50 at its top tier, so a Ravager or a Masochist wearing either has one. The same holds for every other zero here, including the Ravager's and Ritualist's 0 Retaliation.

  

**What a zero does mean is that the class gets no help scaling it.** Nothing compounds from a base of nothing: the per-level scaling is zero, the class has no matching regeneration, and every "increased" source multiplies only what gear supplied. So a Masochist can build an energy shield and it will always be a fraction of what a Ritualist has for the same investment.

  

**For the Masochist it no longer costs resource generation, since 2026-11-24.** Until then it did: the class filled Fervour from health lost alone, and a shield absorbs damage before health does, so every point of energy shield was a point of resource the class did not generate. The project owner changed that on 2026-11-24, and damage the shield absorbs now fills Fervour exactly as health lost does, per 1% of maximum health, as damage a barrier takes does since 2026-12-21; the paragraph led by "A generator is a set of rates" states the rule. What a shield still keeps from the class is what reads health itself rather than Fervour: The Breaking Point converts only the damage that reaches health, and Low Life, The Last Drop and Rock Bottom are measured against health, so a shield delays the low-health states the tree rewards. The passive tree offers nothing for wearing one. Until 2026-08-25 it offered one node, **Rupture Focus**, which stunned nearby enemies when the shield broke. That node was removed with the rest of the Soul Scourge branch, which the project owner replaced because it grew a mana pool on a class whose first vow deletes one. Nothing was put in its place.

  

Class resource **behaviour** is not set here, only the pool size. What each resource does, how it builds and how it decays belongs with the passive trees.

  

### **The Three Death Class Stat Lines**

The Soul Collector, the Necromancer and the Shadow, added on 2026-11-24 with their passive trees. Values are at level 100 with no gear and no attribute points spent. Only the stats any of the three overrides are listed, with energy shield, which none of them takes.



| Stat | Soul Collector | Necromancer | Shadow |
| :-- | :-: | :-: | :-: |
| Maximum Health | 1,798 | 1,273 | 1,377 |
| Maximum Mana | 644 | 961 | 644 |
| Maximum Energy Shield | 0 | 0 | 0 |
| Health Regeneration | 26.75 | 15.85 | 15.85 |
| Mana Regeneration | 10.9 | 19.32 | 10.9 |
| Armor | 0 | 213 | 0 |
| Evasion | 0 | 0 | 0 |
| Damage Reduction | 6.96% | 4.97% | 0 |
| Crowd Control Resistance | 10.92 | 14.9 | 0 |
| Critical Strike Multiplier | 150% | 150% | 160% |
| Area of Effect | 100% | 100% | 90% |
| Movement Speed | 4.2 | 3.8 | 4.4 |
| Class Resource | 100 | 100 | 100 |



**Every stat a Death tree raises by an "increased" percentage has a base, on its class's line, on the default line, or from a flat node the increasing nodes are reached through.** An increase multiplies a base, so a node raising a stat its class has none of is worth nothing to the only class that can take it, which is what happened to two Masochist nodes until 2026-08-31. The Demonic lines met this without it being a rule; the Death lines were made to meet it.



**Soul Collector.** It fights inside its own Siphon, among enemies, and takes power from the dead rather than from what it wears. More health than the default line, twice its health regeneration, and a little flat damage reduction and crowd control resistance, which its tree's Pale Ward, Stolen Strength and Held Close increase. It refuses armor, evasion, energy shield and leech.



**Necromancer.** The summoner of the Death three, and not a second Ritualist: the Ritualist survives at range behind an energy shield, the Necromancer behind bone. It takes armor, a little flat damage reduction and crowd control resistance, to which its Grave limb adds points, a mana pool half again the default's, and less health than the default. It walks behind its army. It refuses evasion, energy shield and leech.



**Shadow.** High single-target damage and critical strikes, low area damage, as its approved draft describes it: a larger critical strike multiplier than the default, which its Blade limb scales, and a tenth less area of effect; less health than the default; and faster on foot. It refuses armor, energy shield, damage reduction and leech: it is not there when the blow lands. **It has no base of evasion, as no class has**: its tree supplies its own. Counterstroke grants flat evasion chance, and every other Evasion node is reached through it, so the limb's increases always have a base under them.



**Where the shapes come from.** In Diablo II the Necromancer gains 1.5 life and 2 mana a level against the Barbarian's 2 and 1. In Path of Exile the Shadow starts with 57 life against the Marauder's 66. So a summoner trades health for mana, and an assassin starts with less health than a fighter. Every number is a judgement under the owner's delegation of unstated numbers, and `docs/DECISIONS.md` has the sources.



### **The Void Class Stat Lines**

The Singularity, added on 2026-12-21, before its passive tree, and The Maw and the Avatar of Madness, each added on 2026-12-22 with its own. Values are at level 100 with no gear and no attribute points spent, for the same stats as the Death table. **A Void character with no point spent in any class tree stands on the Singularity's line**, because the Singularity is the first of the Void's three classes.



| Stat | Singularity | The Maw | Avatar of Madness |
| :-- | :-: | :-: | :-: |
| Maximum Health | 1,694 | 1,709 | 1,169 |
| Maximum Mana | 753 | 644 | 1,070 |
| Maximum Energy Shield | 0 | 0 | 520 |
| Energy Shield Regeneration | 0 | 0 | 104 |
| Health Regeneration | 15.85 | 15.85 | 15.85 |
| Mana Regeneration | 10.9 | 10.9 | 21.6 |
| Armor | 267.5 | 0 | 0 |
| Evasion | 0 | 0 | 0 |
| Damage Reduction | 0 | 4.97% | 0 |
| Crowd Control Resistance | 14.9 | 0 | 0 |
| Critical Strike Multiplier | 150% | 150% | 150% |
| Area of Effect | 110% | 100% | 100% |
| Movement Speed | 3.8 | 4.3 | 4.2 |
| Class Resource | 100 | 100 | 100 |



**Singularity.** It drags enemies together and stands beside them, with no minions in front of it. So it has more health than the default line, some armor and a little crowd control resistance. Its area of effect is a tenth above the default, as the Ritualist's and the Saboteur's are, because area is what the class is about. Its mana is the Saboteur's, between a fighter's and a summoner's. It is slower on foot, because enemies come to it. It refuses evasion, energy shield, damage reduction and leech.



**The Maw.** It has to stand within three metres of what it eats. So it has more health than the default line, nearly 5% damage reduction and it is quick on foot. It also has the Ravager's and the Berserker's Life Leech, 2.98%, which this table has no row for. It refuses armor, evasion and energy shield; its tree adds some of the first two.



**Avatar of Madness.** It keeps its distance from enemies that attack whoever is nearest, so it is faster on foot than the other classes that cast. It has less health than the default line, and an energy shield, which starts to refill after 3 seconds without damage: a madness lasts 3 seconds, and enemies that attack each other do not attack the player. It has the largest mana pool after the Ritualist's and twice the Singularity's mana regeneration. It refuses armor, evasion, damage reduction and leech.



**Every number is a first guess.** The Singularity's were decided by the coordinating session under the owner's delegation of unstated numbers, beside the nearest existing class; The Maw's four stand on the page the owner approved on 2026-12-22, and the Avatar of Madness' six were decided like the Singularity's. Nobody has played it. `docs/DECISIONS.md` has the reasons and the pages read (2026-12-21 and 2026-12-22).



### **Stat Calculation**

Every percentage in the attribute table needs a base to apply to and a rule for combining with other sources. These are those rules, and they apply to gear affixes as well as attribute points.

  

**Attributes scale values, they do not create them.** Health, mana and energy shield come from three places: the class's base value, its per-level scaling, and flat values from gear. Vitality's +2% HP multiplies the result those three produce. It does not generate health on its own. The same holds for Mind and mana, and Spirit and energy shield.

  

**One bucket per stat, one multiplication.**

  

Final Value = Base Value × (1 + Sum of Increases) × Product of More Multipliers

  

Attribute points and every gear affix worded "increased" add together into one bucket per stat, and that bucket multiplies the base once. Only sources worded "more" or "less" multiply separately, and that wording is reserved for **gems, passive tree nodes and enchantments**, where the design already wants outsized effects.

  

**Every node in a passive tree may use that wording, not only its keystones.** Basic nodes, keystones and capstone options are all spent from the same 230 point budget, and a point spent in a tree is a point not spent anywhere else, so the tree as a whole is the place where a player has already paid for an outsized effect. The rule that matters is the one above it: **a gear affix never uses it.** Gear is where a "more" multiplier would be unreadable, because a drop can carry one by accident and a passive node cannot — a node is chosen.

  

This covers the empire upgrade tree as well as the four class trees, it covers capstone options as well as basic nodes, and it covers the things a passive node grants that are not damage. `Economic Zones` gives "+5% more Gold from all sources per point", `Salvage Protocol` gives "25% more crafting materials" and `Thrifty` makes Market items cost "1% less gold per point"; all three are empire basic nodes and all three are correct as written.

  

**An ordinary gear affix is never a "more" multiplier.** It is flat or it is increased. Keeping the multiplicative sources off gear rolls is what keeps a rare drop readable, and it gives the enchantment library a job that ordinary affixes cannot do.

  

**A debuff that increases the damage a target takes is the target's bucket, not
the attacker's.** "One bucket per stat" leaves open whose stat it is, and for
these effects it is the defender's. Ten stacks of Exposed on an enemy add up
among themselves, on that enemy, and the result multiplies against whatever the
attacker's own increases already produced. They do not join the attacker's bucket
and get diluted by it.

  

**The difference is a factor of ten and it lands on a capstone.** Thornwall, a
Bulwark Second Oath capstone option, gives 5% per stack up to 10 stacks. If
Exposed were the attacker's bucket, a Bulwark whose retaliation increases already
run into the hundreds would gain a few percent from a full ten stacks. As the
defender's bucket it is worth close to the full 50%. Open Wounds, a Bulwark basic
node giving 20% increased damage from all sources against a heavily bleeding
enemy, works the same way.

  

**Why the defender's side.** A debuff that grows weaker the more the attacker has
invested is the opposite of how every other scaling source here behaves, and it
would be worth least to the character best placed to use it. Path of Exile, Path
of Exile 2 and Last Epoch all put "increased damage taken" on the defender.
Diablo IV is the exception that tested the other shape: Vulnerable was a separate
multiplier, and patch 1.2.0 froze it at a fixed baseline and pushed every further
source into an additive bucket, because a separate multiplier there was
disproportionately powerful. That is an argument against making a damage-taken
debuff a "more" multiplier, which this is not. It is additive, and additive on
the defender.

  

**Everything in the increased bucket has diminishing returns and every "more" multiplier does not.** That is the whole reason for having two buckets rather than one. A character at +800% increased who adds another +60% increased gains 6.7%; the same character adding a 60% "more" multiplier gains 60%. Two independent 50% "more" sources give 2.25 times, not 2.0 times.

  

| Already held | Another +60% increased is worth | A 60% "more" is worth |
| :-: | :-: | :-- |
| +0% | 60.0% | 60.0% |
| +100% | 30.0% | 60.0% |
| +300% | 15.0% | 60.0% |
| +800% | 6.7% | 60.0% |

  

So the question a player is answering when they compare two items is which independent multiplier they are missing, not which number is biggest.

  

**Gear upgrade level multiplies every affix on that piece.** A +10 piece gives 2.5 times what the same piece gives at +0. **An affix's seven tier ranges are its +0 figures**, each end multiplied by 2.5 at +10 and rounded half up, so a tier 7 range of 23 to 25 reads 58 to 63 on a +10 piece; an implicit is the other way round, stated at its +10 figure (issue #2883, 2026-11-25). Until 2026-12-06 this sentence said every affix value in this document was the +10 figure, which was the rule #2883 replaced; an affix figure quoted here from before that date was written under the old rule.

**There are two ladders and a player pulls both.** An affix tier is one, gear upgrade level is the other, and having both is what makes finished equipment powerful. A tier 7 affix is 3 times a tier 1 one, and a +10 piece is 2.5 times a +0 one, so the two together span about 10x from the worst early roll to the best late one.

Both were eased on 2026-09-03. The tier ladder spanned 7 and the gear ladder 3.52, which multiplied to 32.9x and left a tier 1 roll on an un-upgraded drop at 3.04% of the endgame value -- against 16.7% for the equivalent in Last Epoch. Twelve affixes could not show more than three different numbers early in the game, and three could only ever display 0.0. The endgame values did not change; everything below them rose.

**The tier ladder rises by a constant ratio rather than in even steps**, so the step from tier 6 to tier 7 is worth more than the step from tier 1 to tier 2. That keeps the later tiers the ones worth crafting for, and it is also what keeps a perfect roll from ever beating a roll two tiers above it.

**Gear upgrade level no longer uses the Power Score's upgrade weight.** How much an upgrade is worth to a rating and how much it multiplies the numbers on an item are different questions; for scoring, section IV counts a +10 piece as 11 times the same piece at +0 (3.52 times until 2026-11-24).

  

So 50 points of Vitality is +100% health, not 2.7 times health. Compounding 2% per point would give 7.2 times at 100 points, which leaves no room for gear inside the Power Score ranges in section XII.

  

**Regeneration percentages are increases to a base rate, not percentages of the maximum.**

  

Final Regeneration = Base Regeneration × (1 + Sum of Increases)

  

Read literally as 1% of maximum health per second, 50 points of Vitality would return half the character's health every second. The base regeneration rate is a small flat value per second, supplied the same way base health is. This applies to health, mana and energy shield regeneration alike.

  

**Health regeneration runs at its full rate during combat.** There is no combat suppression and no out-of-combat bonus: the rate above is the rate at all times. The project owner settled this on 2026-09-12, asked directly because this document had never said either way and two enchantment rows turned on the answer. This document states no combat suppression for mana or energy shield regeneration either.

  

**Cooldown reduction divides rather than subtracts.**

  

Final Cooldown = Base Cooldown / ((1 + Sum of Increases) × Product of More Multipliers)

  

The skill supplies the base cooldown and the character's accumulated increases apply on top of it. What the interface shows the player is the effective reduction, which is (Divisor − 1) / Divisor, so a character shown as having 25% cooldown reduction turns a 4-second skill into a 3-second one.

  

**A Heavy's and a Special's increased attack speed is added into cooldown reduction.** Since 2026-12-16 no Heavy skill has a cooldown, the two that place a trap (Gut Wire and Impaler) included, so the rule acts on the Special alone; attack speed shortens every Heavy's use time instead. Ruled by the project owner on 2026-12-13: Final Cooldown = Base Cooldown / ((1 + Cooldown Reduction + Increased Attack Speed) × Product of More Multipliers), the two added and not multiplied, so +50% attack speed shortens a Heavy exactly as 50% cooldown reduction would. Only attack speed's increases count; a "more" multiplier on attack speed, the weapon's own rate and a slow do not. Support, Movement and Ultimate skills keep their cooldowns. The slot is the skill's own, and an attack speed increase scoped to some skills ("melee attack speed") shortens only those skills' cooldowns. `docs/DECISIONS.md` has the ruling and its sources.

**Attack speed makes a repeating skill hit more often in the same length of time.** Ruled by the project owner on 2026-12-13 ("More hits, same length"), and built on 2026-12-14. A spin, a rack of throws, a flicker and a chain of steps divide their stated interval by how much faster than its weapon the character attacks with that skill: the attack speed now over the weapon's own, so an unbuffed character gets the stated interval on every weapon. Every source counts here, increases, "more" and "less" multipliers and slows alike, and a row scoped to some skills reaches only those. The length stays the same, so a 3-second spin swinging every 0.5 s swings every 0.33 s at +50% attack speed: nine swings after its first rather than six, each for the row's figure. A rack's count rises with the same ratio and its length stays. A chain keeps its number of steps and takes them sooner. No interval falls below 0.05 s. Aura pulses, a self-buff's ticks, a summon's spawns, a taunt and a held charge keep their stated times. The basic attack and a skill's own swing are asked with that skill's tags. `docs/DECISIONS.md` has the ruling and its judgements.

  

**A "more" multiplier divides here as well, rather than multiplying.** Cooldown reduction is a rate: an increase makes the interval shorter, so a "more cooldown reduction" source has to make it shorter too. Multiplying would make a cooldown reduction gem lengthen the cooldown. Because both buckets divide, no number of them brings a cooldown to zero, which is why the stat needs no cap.

  

| Efficacy Points | 4-Second Skill Becomes | Shown As |
| :-: | :-: | :-: |
| 25 | 3.20s | 20.0% |
| 50 | 2.67s | 33.3% |
| 100 | 2.00s | 50.0% |
| 100, plus gear worth another 3.00 | 0.80s | 80.0% |

  

Dividing rather than subtracting is what keeps this from breaking. Subtracting 1% per point would reach zero cooldowns at 100 points of Efficacy. Dividing, all 100 points halve every cooldown, gear pushes further with each point worth progressively less, and zero is unreachable. No cap is needed, and no point is ever wasted.

  

Damage-over-time frequency uses the same form, because it is also a rate. Area of effect at +2% per point stays additive, because a larger radius has no runaway.

  

**Caps.**

  

| Stat | Cap | Hard or Soft |
| :-: | :-: | :-: |
| Resistances | 70% | Soft. Resistance above it is worth having; one enchantment raises the cap itself, to a ceiling of 90%. |
| Evasion | 60% | Hard. Applied after overwhelm, as resistance's cap is after penetration. |
| Crit chance | 100% | Hard, and nothing raises it; one enchantment lowers it, to a personal ceiling of 30%-50%. Above the cap it means nothing, except to a character who has taken the one Berserker keystone that converts the excess into critical strike multiplier. That keystone does not lift the cap; the chance itself still stops at the character's own ceiling. |
| Damage reduction | 75% | Hard. The same figure as the armor cap, and nothing penetrates it, so points above it are worth nothing. |
| Block chance | none | No cap. A block is not a full avoid. |
| Cooldown reduction | none | No cap needed. The formula cannot reach zero. |

  

Over-capping resistance matters because Overwhelm reduces effective resistance whenever the player fights above their Power Score, so the headroom is what keeps a character at the cap in practice. Over-capped resistance contributes no Power Score, as section IV states.

  

**Avoidance.** Evasion and block behave differently and are not interchangeable.

  

  - **Evasion avoids an attack completely, but applies only to direct attacks.** Area damage lands regardless of evasion, unless a worn row says otherwise. No blow meets an evasion chance above 60%, for players and creatures alike: the cap is applied after Overwhelm is subtracted, so evasion held above 60% is still worth having, because it absorbs Overwhelm. The project owner ruled the cap hard on 2026-12-16; until then it was written as soft and the game did not apply it.
  - **Block reduces the damage of a blocked hit by 50%, it does not prevent it.** Block chance is the chance that reduction applies.
  - **Block applies to area damage as well as direct attacks.** A raised shield helps against an explosion in a way that dodging does not.
  - Because a block removes half the damage rather than all of it, block chance needs no cap. A character at 100% block chance has 50% damage reduction, which is strong but is not immunity.

  

**What makes a hit area damage is its tags, not its shape.** A skill deals area damage when its tag list carries `Type.AOE.PointBlank`, an explosion centred on the caster or the target, or `Type.AOE.Aura`, a radius that moves with the caster. 37 of the designed skills already carry one of the two.

  

**`Type.AOE.Persistent` does not make a hit unevadable.** It means the skill leaves a zone behind — burning ground, a cloud — and describes that zone rather than the blow. Flamedart is tagged `Keyword.Charge, Type.AOE.Persistent`: the charge makes contact and can be evaded, and the fire trail it leaves damages whatever stands in it. A zone's own damage is area damage, decided where the zone deals it.

  

**A skill with no area tag deals a direct hit.** Cinderslash is `Type.Strike, Type.Melee` and nothing else, so it is one sword blow and evasion applies to it. Being a Strike does not by itself make an attack unevadable, or every melee skill in the game would ignore evasion.

  

### **The Damage Calculation**

One incoming hit is resolved in this order. Each step operates on what the previous step left.

  

| Step | What happens |
| :-: | :-- |
| 1. Evasion | Direct attacks only. An evaded hit stops here and does nothing. A tick of damage over time is not a direct attack and is never evaded. The chance met is the evasion held less the attacker's Overwhelm, then at most 60%. |
| 2. Block | Removes 50% of what remains. Applies to area damage as well. |
| 3. Armor | Reduces damage by `armor / (armor + K)`, where K is 800 × the difficulty tier, capped at 75%. |
| 4. Resistance | The attacker's Penetration and any Overwhelm are subtracted first, then the result is capped at 70%. |
| 5. Damage reduction | The flat percentage stat, capped at 75%. |
| 6. Damage taken | The defender's own `damage_taken` stat, as a percentage where 100 is normal. A second stat, `damage_over_time_taken`, applies as well when the hit is damage over time. |
| 7. Mana | Only for damage over time, and only if an enchantment grants it. |
| 8. Energy shield | Absorbs before health, one for one. Absorbs damage over time too. A bleed deals nothing while it stands, and a Void Splinter goes past it to health. |
| 9. Health | Takes whatever is left. |

  

**Damage taken sits after every mitigation layer and before the pools that
absorb.** Steps 2 to 5 are each a multiplication of what the previous step left,
so a further multiplier placed anywhere among them gives the same number. The
boundary that is real is the energy shield, which is a minimum rather than a
multiplication: putting damage taken before it means a bigger blow spends more
shield, which is what "you take 20% more damage" says. Path of Exile and Path of
Exile 2 both resolve a hit in that order, and `docs/DECISIONS.md` carries the
sources and the reasoning.

**A source that says "more" or "less" damage taken is a separate multiplier, and
one that says "increased" or "reduced" joins one additive sum.** Damage taken is
one stat and it goes through the same three buckets as everything else, so a
character with a 20% more and a 25% less takes 1.20 × 0.75 of a hit rather than
0.95 of one.

**Damage taken from one source is a damage taken modifier that asks about the
hit.** "You take 20% less damage from spells" is a `damage_taken` row in the
"more" bucket at -20 with the condition `hit_is_spell`, so it multiplies only a
hit that is a spell. It is not damage reduction: the 75% cap belongs to the flat
damage reduction stat alone and does not reach it, and like every "less" it
removes at most 99% of a hit. Each such row is a multiplier of its own, so a
character at the 75% cap who takes 50% less damage from spells takes
0.25 × 0.5 = 12.5% of a spell. A row that says "increased" instead joins the
additive sum, as above. The four tags `Stat.Defense.Global`,
`Stat.Defense.Melee`, `Stat.Defense.Spell` and `Stat.Defense.Ranged` on the
workbook's Tags sheet sort these rows; they are not four stats. Ruled by the
project owner on 2026-09-11 (issue #666).

**A hit records three facts: whether it was struck in melee, whether it came
from range, and whether it was a spell.** A projectile counts as ranged. An
attack is any hit that is not a spell, so "melee attacks" and "ranged attacks"
leave out a spell even when the spell fires a projectile, which is where Path of
Exile draws the line. "Damage from Boss enemies" asks whether the attacker is a
Boss or a Cataclysm Boss; a Herald is not one. **Only a hit meets these
conditions.** A damage over time tick is not a hit, and the character sheet,
which has no hit to ask about, shows none of them.

  

**A critical strike is not one of these nine steps.** The nine are what the
defender does to a hit and they take the hit's size as given. A critical strike
belongs to whoever is swinging: it is rolled against the attacker's critical
strike chance and multiplies the whole finished hit, before block, armor,
resistance, damage reduction, damage taken and the energy shield all take their
share of the larger number. A critical strike is mitigated exactly like any other
hit and is not a way past any layer.

**It is rolled once per hit, and only a hit can roll it.** Damage over time
cannot critically strike. That is what both games in the genre with this layer do:
Last Epoch states that a damage over time effect is not a hit and so cannot be
dodged and does not deal critical strikes, and Path of Exile states that damage
over time cannot critically hit. It also follows the shape this design already
has, which gives damage over time three scaling levers of its own and treats
critical strikes as the direct-hit lever.

**A summoned minion never critically strikes**, which the Minions section already
states. Its damage is a share of its summoner's, and the share was set on the
understanding that no critical strike layer compounds with it.

**Nor does a payout of damage banked from earlier blows.** An Infernal Brand's
explosion is five of its creature's hits, one banked per stack, and never a
critical strike; the overkill explosion and a minion's death blast are the same.
A brand is built by hits alone, and a tick of damage over time is not a hit
(issue #2874).

  

**Armor uses a curve, not a subtraction.** `armor / (armor + K)` never reaches 100%, so no amount of armor is immunity, and it has natural diminishing returns so the first points matter most. K rising with the difficulty tier is what stops armor earned early from keeping its value forever: 371 armor is worth 32% at tier 1 and 5% at tier 8.

  

**Penetration is applied before the 70% cap, not after.** This is the rule that makes over-capping worth anything, and it is the reason the cap is described as soft. Against 30 penetration, a character at 100 resistance still sits at the 70% cap, while one at exactly 70 drops to 40%. Capping first would make every point above 70 worthless and contradict the design's own allowance for over-capping via affixes. Overwhelm is subtracted at the same point and for the same reason.

  

**Penetration is a player stat. Enemies reduce resistance through Overwhelm instead.** Ordinary enemies carry no Penetration value of their own; what cuts into a player's resistance is the Power Score gap, described below. An enemy modifier may still grant penetration as a specific effect, in the same way it grants a burning aura.

  

**Armor penetration and resistance penetration are separate stats.** Affixes grant them separately — ignoring armor and ignoring resistances appear as different modifiers throughout the enchantment tables. Piercing weapons add their 20% on top of whatever gear provides, up to all of a target's armor.

  

**Flat damage reduction stops at 75% for the same reason armor does.** It is the flattest of the layers — no curve, no roll, no per-type split, and it applies to every kind of damage in every situation — so it is the one that would run away without a stop. Nothing penetrates it, unlike resistance, so every point past 75% is worth exactly nothing and the cap is a hard one. The figure is the armor cap's, so that one number is the most any single unconditional layer removes. Path of Exile caps the closest thing it ships at 90%, but that 90% covers physical damage alone where this covers all eight types, so the wider layer is held to the tighter number. Nothing reachable from gear goes near it: 14 pieces may each carry one roll of the affix at 2%, which with a Ravager's class base is 35.95% at the absolute most. What the cap binds is the passive trees and enchantments.

**Damage reduction has two buckets, and only the first is capped.** The defensive side follows the same shape as the offensive pipeline, which is `(base + flat) x (1 + increases) x more1 x more2`. Most sources of flat damage reduction — affixes, a class base, most passive tree nodes — add into one pool, and it is that pool the 75% cap binds. A source that says **multiplicative** is a "more" multiplier instead: it removes a share of what the layers before it left, and it is its own factor rather than joining the pool.

  

| Two sources of 20% | What they remove together |
| :-- | :-- |
| Both in the additive pool | 40%, and the pool is then capped at 75% |
| Both multiplicative | 36%, because the second removes a fifth of the 80% the first left |

  

**Multiplicative sources are not capped because they cannot reach immunity.** Every factor removes a share of what is left, so the product never reaches zero however many are stacked. That is the same reason cooldown reduction needs no cap: the formula cannot reach the bottom. A single source removing 100% would be exact immunity, so no source may state that, but there is no bound on how many may combine.

  

**"Multiplicative" and "more" are the same word.** Ten passive tree nodes grant damage reduction and say "(multiplicative)": nine in the Bulwark tree and one in the Saboteur tree. They mean "more", in the sense Path of Exile and Last Epoch both use it. The offensive pipeline above already uses "more" for exactly this, so the two sides of the game describe one idea.

  

**No combination of these layers reaches immunity.** Each has either a cap or a curve that cannot reach zero damage.

  

**That is a statement about the combination, and the per-layer caps do not enforce it.** Armor and resistance sitting at their own caps stop 92.5% of a hit together, with neither one over its limit. For the player that is the intended shape: mitigation is most of what gear is for, and a geared character stopping 89.9% is the figure the enemy damage numbers were fitted against. For an **enemy** there is a ceiling on the combination, in section X.

  

### **Energy Shield**

Energy shield is a distinct defence with its own rules, not a second health bar.

  

  - **It absorbs damage over time as well as hits, with two exceptions: a bleed deals nothing while it stands, and a Void Splinter ignores it.** Poison, burn and every other kind of damage over time are absorbed like a hit; the project owner decided that on 2026-09-18, reversing the rule that no damage over time reached the shield. **A bleed tick deals no damage at all while the shield is above nought, and resumes against health once the shield is gone.** It uses nothing up either: a temporary absorb and mana taken first for damage over time are not spent on it (ruled by the coordinating session the same day). The project owner, 2026-11-26: "Bleed deals no damage while the target has energy shield. Can bleed a magical barrier after all, so you'd need to hit actual health." Until then a bleed went straight past the shield to health. **A Void Splinter's ticks go straight to health and leave the shield whole** (ruled the same day), as a blow of a creature carrying Soul Eater does. Three rows that named bleed and the shield were ruled the same day. **The drawback "Energy shield can now be effected by bleed"** makes a bleed drain its holder's shield one for one and then health, where otherwise it would deal nothing, so it stays a drawback. **The Ritualist's Warded keystone** now reads "Your Energy Shield absorbs damage that would bypass it", the owner's choice: with it, a Void Splinter's tick and a Soul Eater creature's blow come off the shield like any other blow while the shield stands, and a bleed is still held off rather than turned into a cost. Until then Warded read "absorbs damage over time as well as hits", which had let only a bleed in since 2026-09-18. **The enchantment "10%-20% of bleed damage you take is taken from your energy shield instead of your health"** could do nothing under the new rule and became "You take 10%-20% less damage from bleeding", the owner's choice.
  - **It refills 3 seconds after the character last took damage.** Taking damage again inside that window restarts the wait.
  - **It refills at about a fifth of its own maximum per second, so a full shield takes about 5 seconds however large it is: 4.8 to 5.5 seconds since each item's implicits became whole numbers (2026-11-25).** Every item base granting maximum energy shield grants that rate alongside it, and so does every class: the Vestment's 48 at +0 comes with 10 a second, and the Ritualist's class line with a fifth of its own. **The flat energy shield and flat energy shield regeneration affixes are two separate choices, and are not held to a fifth:** a character who stacks regeneration refills well under five seconds, which the whole-number affix ranges allowed (issue #2883; ruled 2026-11-25). A class with no energy shield of its own therefore refills the one it builds from gear at the same speed the Ritualist refills its own. Path of Exile recharges 20% of maximum energy shield per second after its own delay, which is the same figure.
  - **Two things move that 5 seconds, both deliberately.** The increased energy shield regeneration affix shortens it, to 3.4 seconds on four pieces and 2.0 on twelve. The increased maximum energy shield affix lengthens it, because it raises the pool and not the rate: 7.4 seconds on four pieces and 12.2 on twelve. A bigger shield taking longer to come back is the trade for having it.
  - **Damage over time restarts that wait as well.** So damage over time holds the shield empty while it ticks, whether the shield absorbs it or it reaches health past the shield, as a Void Splinter does. **A bleed tick that dealt nothing does not restart it**, because nothing landed, so a bleed alone never keeps a shield from refilling: it waits for the shield to break.
  - **Magic weapons strip 10% more of it** per hit than other sub-types.
  - Breaking the shield is a distinct event that other effects can trigger on.

  

Most classes have no energy shield at all. It is given to classes that thematically warrant it, such as casters: the Ritualist and the Avatar of Madness.

  

### **Resistances**

There are eight resistances, one per damage type. Each caps at 70%. Resistance is reduced by Overwhelm when the player fights above their Power Score. Over-capping resistance is possible via any resistance affix, and raising the 70% itself is possible only via enchantments; see Maximum Resistance below.

  

### **The difficulty tier takes resistance off the player**

From difficulty tier 4 onward a player loses **15 resistance of every type per tier**. Nothing is taken at tiers 1, 2 and 3. It applies to the player and never to an enemy.

  

| Difficulty tier | Taken off | Resistance needed to sit at the 70% cap |
| :-- | --: | --: |
| 1 to 3 | 0 | 70 |
| 4 | 15 | 85 |
| 5 | 30 | 100 |
| 6 | 45 | 115 |
| 7 | 60 | 130 |
| 8 | 75 | 145 |

  

**Why the number a player chases has to move.** The cap does not, so before this a player needed exactly 70 at every tier from the first to the last. A target that never moves is what forced every resistance affix to be small: the stat only ever needed filling once, so each affix had to be a small share of 70 or a handful of pieces reached the cap. The worst roll of the all-resistances affix was 0.60, which no player can feel. Moving the target is what buys the room for larger numbers.

  

**The three resistance affixes doubled on 2026-09-04 to match**, to 40 for one type, 28 for two and 12 for all eight. Seventeen pieces can carry one, and at the old values reaching 145 with the all-eight affix would have taken 24 of them. Doubling leaves the cost where it was, about twelve affixes, and doubles the number printed on the item.

  

**A character with no resistance goes negative, and that is the point.** The floor is −100, so at difficulty tier 8 one wearing none at all sits at −75 and takes 75% more of every damage type. That is what makes this a difficulty lever rather than a tax: it is the thing that stops a character walking into the last tier in the gear of the first.

  

**Where the shape comes from.** Path of Exile 2 takes 10 points per act, 60 in total, so a player needs 135 to sit at a 75% cap by the end of the campaign. This is that shape with the ramp starting later, because the early game is where a worthless affix already hurts most.

  

**Nothing in the game shows a player their resistance yet**, so the `Cataclysm.ShowResistances` console command prints each of the eight, the penalty, and what a hit actually meets. A character sheet is owed and is tracked separately.

  

### **Overwhelm**

There is no hard gate on difficulty. A player may enter any dungeon at any time. What stops a character walking into content far above them is Overwhelm: an enemy above the player's Power Score strips the player's mitigation in proportion to the gap.

  

Overwhelm = min(50%, 25% × (Enemy Score − Player Power Score) ÷ Tier Width)

  

Tier Width is the difference between the maximum Power Score of the current difficulty tier and that of the tier below it.

  

**Overwhelm strips every kind of mitigation, not only resistance.** Armor, block, evasion and resistance are all reduced. This is what stops a character sidestepping the mechanic by choosing a different defensive layer.

**One exception: the Ravager's keystone Ironhide halves what Overwhelm takes from its holder's armour.** Resistance, block and evasion stay fully overwhelmed, so armour alone cannot be used to sidestep the rule, and a keystone named for its armour protects it. The project owner ruled it on 2026-11-24 ("Yes, but only halve it"); `docs/DECISIONS.md` has the entry.

  

**It is rated against tier width rather than a flat number of points.** A flat step is worth 17% of a tier 1 tier width but only 6% of a tier 8 one, which made a fully geared tier 1 player lose 13% of their mitigation at their own final boss while a fully geared tier 8 player lost 47% at theirs. Rating against tier width makes the same relative shortfall cost the same everywhere.

  

**It shrinks to nothing as the player out-powers the content.** A player whose Power Score meets or exceeds an enemy's loses nothing at all. This is the difference between Overwhelm and a fixed penalty: gearing up is what removes it, so it pushes the player toward progression rather than taxing them permanently.

  

**Enemy rarity produces an Overwhelm ladder by itself**, because rarity already raises Enemy Score. At tier 8, a player at that tier's maximum Power Score loses 8.4% of their mitigation to a Common enemy and 20.9% to a Cataclysm Boss, with no per-rarity number written anywhere.

  

**This is the reason to over-cap resistance.** Resistance above 70% is the headroom Overwhelm eats into. A character at exactly 70% loses mitigation the moment they fight above their score; one at 95% stays at the cap until the gap is wide.

  

### **The Final Fight Is Never Safe, and That Is Deliberate**

**A player at the absolute ceiling of their own difficulty tier is expected to lose between one Cataclysm dungeon run in six and one in five.** Between 16% and 21% at every tier. That is intended, not a tuning accident.

  

**It is one run in five, not one attempt in five.** Dying in the Cataclysm boss dungeon ends the run. There is no retry.

  

**The Cataclysm Boss out-scores the maximum player Power Score of its own tier at every tier**, from 2.0 times at tier 1 down to 1.2 times at tier 8. So there is no amount of gear reachable within a tier that makes the fight safe, and the question "what Power Score clears it" has no answer on its own — only "what Power Score brings the death chance down to X", and the answer to that is always above the tier's own ceiling.

  

**Why it is built this way.** Overwhelm has no hard gate: being out-scored strips mitigation in proportion to the gap rather than refusing entry. A Cataclysm Boss the player could out-score would make the final fight of a maxed run a formality. Leaving it above the ceiling means the last fight is decided by the odds, and the empire layer is what the player spends between runs to change those odds.

  

**The 16% to 21% is a measurement of the current model, not a target the model was fitted to.** It falls out of the Overwhelm rate, the per-floor risk, the boss risk multiplier and the enemy score formula, none of which were set with this figure in mind. It is written down so that a change to any of them can be seen to have moved it. `sim/tests/test_power_threshold.py` fails if it leaves a band of 10% to 30% at any tier.

  

Measured at 125 floors, the midpoint of the 100 to 150 the Cataclysm boss dungeon spans, with no dungeon modifiers and no subtype.

  

**Ruled 2026-12-02 and 2026-12-04, not yet built (#3037): the floors are replaced by one boss arena per active Cataclysm, and this band with them.** The project owner chose to keep today's campaign win rate rather than this band ("Keep today's win rate"), and accepted that a player at the top of their tier then dies against the earned boss in about a third of attempts at tier 1 and more at higher tiers ("Yes, acceptable"). The figures at the ruled constants are in "The Cataclysm dungeon as boss arenas". The band above describes the floor dungeon the game builds today, and stays until the arenas are built and measured.

  

### **Maximum Resistance**

Over-capping and raising the maximum are two different things and are easy to confuse. **Over-capping** is having more than 70% resistance, which any resistance affix does and which is worth having because penetration and Overwhelm are subtracted before the cap. **Raising the maximum** moves the 70% itself, so more of a hit is actually stopped.

  

**Only enchantments raise the maximum. No affix may.** One positive enchantment does it, "You have +10 maximum resists", and three negative enchantments lower it. That placement is not incidental: every affix has seven tiers and can appear on several pieces, and maximum resistance does not tolerate that range. Enchantments have one value rather than seven, carry a weight from 1 to 4 controlling how rare they are, appear only on Legendary items and above, and take one of the four slots a regular affix would have used. The maximum resistance enchantment is weight 1, which is the rarest and most powerful tier.

  

**The maximum is hard capped at 90%.** Two of that enchantment reach it and a third is wasted.

  

| Figure | Value | What it is |
| :-- | :-: | :-- |
| Base cap | 70% | Where a resistance caps with nothing done about it |
| Ceiling on the cap | 90% | Hard. No stacking goes past it |
| Damage taken at the base cap | 30% | |
| Damage taken at the ceiling | 10% | Three times less than at the base cap |

  

**Why there is a ceiling at all.** Damage taken is proportional to 100% minus resistance, so the last points are worth far more than the first. Going from 70% to 80% removes a third of what still gets through; 80% to 90% removes half of what is left; 100% removes all of it. A modifier that is worth more the more of it you take needs a hard stop rather than careful pricing.

  

**Where 90% comes from.** Path of Exile caps resistances at 75% and hard caps maximum resistance at 90%, reached in 1% steps from rare modifiers, and it exists there for this reason. It is the only figure available from a shipped game and the ratio it produces carries over: 75% to 90% is a 2.5 times reduction in damage taken there, and 70% to 90% is 3 times here.

  

### **Applying Damage Over Time and Other Effects**

Bleed, poison, disease, void splinter and the other effects a player can inflict are applied by chance on hit. Gems grant that chance, and so do affixes.

**Any blow that landed and dealt more than nought can carry one, its energy shield's part counted.** The project owner, 2026-11-26, "I agree, fix it", removing the rule of 2026-09-02 (#917) that such a blow had to take a tenth of the target's maximum health. A blow that killed carries nothing, and an ailment the skill itself states (a skill row's own `Bleed=1`, say) applies whether or not the blow hurt. **The stun keeps its tenth**: a stun still needs the blow to take 10% of maximum health. **A bleed is the one exception: it applies only from a blow that reached health.** The project owner, the same day: "bleed should be the only ailment that doesn't apply against energy shield. The rest should work." So a blow the shield takes whole can poison, burn or splinter its target, and cannot bleed it, whether the bleed is chanced or the skill's own. These rules hold for ailments laid on the player as for those the player lays.

  

**A skill whose own description says it applies one has 100% chance for it, and the character's own chance is added.** It always applies it, and what gear, gems and passives give makes it stronger: 100% and 45% from gear apply it at 1.45 times its strength. A skill that states a chance below 100% adds the same way: 30% and 45% are 75%. A skill that states a strength of its own adds too: twice its strength and 45% are 2.45 times. One blow applies the ailment once, and the character's chance of that ailment is not rolled a second time. The project owner, 2026-12-03: "This way the players own bleed chance counts towards it as well and it scales appropriately with the magnitude and such"; built 2026-12-30. It is how every War skill applies bleed and every Demonic skill applies burn, for a skill cast by hand, by a trap or by a gadget, and for the ground a skill leaves. The skill's pop-up says the chance and the strength. A minion's or a thrall's ailments keep to their own chances, and an effect whose size the skill states, such as a slow of 30%, keeps that size.

  

**An enemy carries at most one stack of each ailment and damage over time effect the player applies.** One enemy is bleeding or it is not. There is no counting stacks on a screen full of enemies. **A debuff the player places on an enemy that lowers one of its stats may stack**, and three enchantments do: "Strike skills reduce enemy armor by 3%-6% per hit for 5 seconds, up to 6 stacks", "Hitting an enemy reduces their armor by 2%-4% for 5 seconds, stacking indefinitely" and "Each melee hit you take reduces the attacker's damage by 3%-5% for 3 seconds, stacking up to 5 times". The project owner narrowed the rule to ailments and damage over time on 2026-11-17 (issue #913); until then it covered every effect the player applies. Last Epoch's armor shred and Path of Exile's Withered are the genre's precedent for a stat-lowering debuff that stacks on an enemy.

  

**Damage the Masochist has converted is not an applied effect and holds no stack.** The Breaking Point "converts all damage you take into Bleeding over 5 seconds", and that is said of each blow: each converted blow runs as its own bleed for its own 5 seconds, beside every other one and beside any bleed an enemy has applied, so nothing converted is ever lost to a stronger bleed or merged into a weaker one. It is the leech rule ("Each hit starts its own 3-second payout") with the sign reversed, as the health debt is. A cleanse removes the enemy's bleed and keeps the converted damage, which is damage already taken. The character still reads as Bleeding while either runs, and the two are one debuff for every count of debuffs carried. Ruled by the coordinating session on 2026-11-01. Issue #2275.

  

**Converted damage's total is fixed when it is converted.** The blow met every defence the character has before The Breaking Point turned it into a bleed, so its ticks meet none of them again: not block, armour, resistance, damage reduction or damage taken. No "debuffs on you" or "damage over time taken" wording changes it either: Vessel Unbroken does not silence it, Vessel of Plagues, Wound Channeling, Symphony of Pain and Echoes of Agony neither raise nor lower it, and no duration stat lengthens it, because the node says "over 5 seconds". Ceaseless Penance does not hold it, and Stigmatic does not remove it. It still counts as a bleed and a debuff for every condition that asks, and its ticks are still paid from the temporary absorb, the mana a row puts first and the energy shield, which decide who pays and not how much; immunities and the saves from a lethal blow meet it as they meet any damage. Decided by the project owner on 2026-11-01 ("No: stored total is fixed"), with the rest ruled by the coordinating session the same day. **And it is never damage the Masochist dealt**, though the Masochist laid the bleed on itself: it leeches nothing, no "damage you deal" row reads it, it does not record the Masochist as struck by itself, and a Masochist it kills dies credited to nobody. Ruled by the coordinating session on 2026-11-01. Issue #2664.

  

**A damage over time effect deals a fixed amount per tick.** It is not a total handed out in instalments. A bleed that deals 20 damage per tick, ticks once per second and lasts 5 seconds deals 100 damage in total, and every one of those three numbers can be raised on its own.

  

**The number an effect states in the DoTs sheet is what ONE TICK deals, not a total.** Burn is written as 4 seconds and 25 damage, and that means 25 damage every second for four seconds, which is 100 altogether before the attacker's three damage over time stats. Reading it as a total was what the engine did until 2026-08-24, and under that reading raising the tick rate delivered the same damage sooner and added nothing, so Damage over Time Frequency could not be worth anything. The sheet has no column headings, which is why this had to be stated rather than inferred; `docs/DECISIONS.md` carries the reasoning.

  

**An ailment's damage is a flat amount, not a share of the hit.** Bleed, Poison, Disease, Burn and Necrosis all state a plain number of damage per tick. Only two things raise it: the three damage over time stats, and the magnitude an ailment gains from chance above 100%. A share of the hit would multiply twice, because the hit itself grows about fifteenfold from difficulty tier 1 to tier 8 and those stats multiply on top of that — measured, a share-of-the-hit burn reaches thirteen times a Common enemy's health from one application at twelve affix slots at tier 8, while the flat amount stays between 70% and 107% of it at every tier. The project owner chose the flat amount on 2026-08-24. `docs/DECISIONS.md` carries the measurements and the reasoning.

  

**Void Splinter is the one exception, and it is deliberate.** It states a share of the target's current health rather than a flat amount, which makes it the ailment that scales with how much health the target has rather than with anything the attacker did. That is what it is for. The damage over time damage stat does not raise that share, while frequency and duration do, and bosses are protected from it: it never takes a boss below half its maximum health. The project owner decided the first and asked for the protection on 2026-09-11 (#915); the half is a judgement `docs/DECISIONS.md` records with its sources.

  

**Every number in this section is a column of the DoTs or Debuffs sheet, and there are six of them.** Until 2026-08-24 there were two, a duration and a percent of the hit, and that was not enough to write these effects down: Cripple's 30% slow, Weaken's 20% damage reduction, Shred's 10 resistance, Necrosis's 25% healing reduction and Void Splinter's 1% of current health had nowhere to go, and neither did any of the caps. So seven of the eleven effects stated their real numbers in prose in a Description column and nothing reading the table could see them. Four columns were added — a strength, a cap on that strength, a cap on the duration, and a percent of the target's current health for an effect measured against the target rather than against the hit.

  

**Those three sheets deliberately have no heading row**, so `docs/README.md` is the only place that says what each column holds and it has to be kept current when one is added. `tools/tests/test_status_effect_numbers_match_their_prose.py` checks that a number in a column still agrees with the sentence that states it, in both directions, so the prose and the data cannot drift apart the way they did before.

  

| Metric | The stat that raises it | What raising it does | Total damage |
| :-- | :-- | :-- | :-- |
| Damage per tick | Damage over Time | Each tick hits harder | Rises |
| Tick rate | Damage over Time Frequency | More ticks in the same time | Rises |
| Duration | Damage over Time Duration | The effect runs for longer | Rises |

  

**Each of the three is a stat on the character sheet with a baseline of 100%, and each has one affix worth 52% at T7.** One set of three is shared by every damage over time effect rather than each ailment having its own; "Scaling Damage Over Time" carries where the 52% comes from and why it had to be solved for all three at once.

  

**All three multiply.** A character with 48% more of each does not deal 148% of the base total; it deals 1.48 × 1.48 × 1.48, which is 324%. That is deliberate and it is the reason the three are separate stats rather than one. It also means the values on the affixes and attributes that grant them cannot be set one at a time — see "What Affixes Do Not Grant", which forbids an ordinary affix from being a "more" multiplier, and note that three ordinary increases on the same output produce the same curve as one.

  

**This is the opposite of what Path of Exile and Last Epoch do**, and it is a deliberate departure. Both of those define a damage over time effect as a total spread across a duration, so ticking faster delivers the same total sooner and adds nothing. The reasoning for going the other way is in `docs/DECISIONS.md`.

  

**Chance to apply caps at 100%. Everything above it becomes magnitude instead.**

  

| Chance from all sources | What happens |
| :-- | :-- |
| 60% | Applies on 60% of hits, at its normal magnitude |
| 100% | Applies on every hit, at its normal magnitude |
| 250% | Applies on every hit, at 2.5 times its magnitude |
| 800% | Applies on every hit, at 8 times its magnitude — a 700% increase |

  

**Why the overflow is not simply wasted.** Ailment chance comes from two sources that both scale hard: affixes, and gems, where the gem applying bleed reaches 150% chance on its own at Cataclysmic rarity. Without this rule a build would hit the cap and every point past it would be dead, so an ailment build would stop progressing at exactly the point it was coming together.

  

The chance summed is the total across every source: affixes, gems, keystones and enchantments alike.

  

**This rule is about the chance to apply an ailment. Critical strike chance is deliberately outside it.** The caps table calls critical strike chance hard-capped at 100% and means it: chance past the cap is wasted rather than converted, unless the character has taken the one Berserker keystone that converts the excess into critical strike multiplier. The two rules read as though they contradict each other and they do not; this one does not reach critical strikes. That ambiguity is what issue #658 was opened for.

  

**What magnitude scales depends on the effect, and it is never wasted.**

  

| The effect has | Magnitude scales |
| :-- | :-- |
| Damage over time, with no cap on it | The damage |
| A strength with a cap, such as a slow | The strength up to that cap, then the duration instead |
| No strength axis at all, such as Stun | The duration |
| Madness | Nothing. A madness lasts its 3 seconds, or the seconds a skill states, however high the chance |

  

**The effects a player can apply**

  

| Effect | What it does | Magnitude scales |
| :-- | :-- | :-- |
| Bleed | 20 damage a second for 5 seconds, and double damage while the target moves | The damage |
| Poison | 20 damage a second for 8 seconds | The damage |
| Disease | 12 damage a second for 6 seconds, and on the target's death it spreads its remaining duration to the 2 nearest enemies within 5 metres | The damage |
| Burn | 25 damage a second for 4 seconds | The damage |
| Void Splinter | 1% of current health per second over 4 seconds | The damage |
| Necrosis | 10 damage a second for 10 seconds, and denies the target all healing for that time, dealing the denied amount as damage over the following 5 seconds | The damage. The healing denial is already total, so magnitude extends the duration rather than raising it |
| Madness | The enemy attacks anything nearby, friend or foe, for 3 seconds | Nothing |
| Cripple | Reduces the enemy's movement and attack speed by 30% for 4 seconds | The reduction, to a cap of 80%, then the duration |
| Shred | Reduces the enemy's resistance by 10 for 6 seconds | The reduction, until that resistance reaches zero, then the duration |
| Weaken | Reduces the enemy's damage by 20% for 5 seconds | The reduction, to a cap of 80%, then the duration |
| Stun | The target cannot act for 0.75 seconds | The duration, to a cap of 3 seconds, and then nothing |

**On an enemy, a Shred of any damage type lowers the one resistance it has.** An enemy has one resistance, which meets
all damage. A target with a resistance for each damage type, such as the player's double or a Corrupted Stalker, loses
the one the Shred names. The same holds for every effect that lowers a resistance, such as Battle Cry and Abyssal Aura.

**An effect a creature applies is sized from that creature, not from this table.** The figures above are what a
player applies. The Hellfire Aura enemy modifier burns whoever stands within 6 metres of its carrier for 9% of the
carrier's weapon damage a second, so the burn grows with the tier, the ring, the floor and the creature, as the
creature's own hits do. A Corrupted Stalker's skills apply these effects at the table's figures times the damage
multiplier its hits carry; the corrupted double, which carries the player's own numbers, applies them at the player's
figures. Ruled on 2026-11-19 (issue #2749): until then the aura burned for the table's 25 a second at every tier, three
to fifteen times a tier 1 creature's hit, and a new character died to it on its second floor.

  

**No ailment is meant to be the best one. Each is meant to be the best in a different situation.** That is a requirement rather than an observation, stated by the project owner on 2026-08-24: in every game in the genre the damage over time effects end up interchangeable and one of them is simply strongest. So each of the six is separated by a condition rather than by a number, and which one a build wants depends on what it is fighting.

  

| Effect | The situation it is for | Why |
| :-- | :-- | :-- |
| Burn | A target dying quickly | Shortest at 4 seconds and the highest rate, so the most of it lands before the target dies |
| Poison | A long fight | Longest at 8 seconds and a lower rate, so it only pays out in full against something that survives |
| Bleed | A target that has to chase or flee | Deals double damage while the target moves: 200 over its 5 seconds against a moving target, the most of any ailment with a flat figure, and 100 against one holding still. Deals nothing while the target has energy shield |
| Disease | A pack | Spreads its remaining duration on the target's death, so its value rises with how many enemies stand together |
| Void Splinter | A large health pool | A share of the target's health rather than a flat amount, so it is the only one indifferent to how big the target is |
| Necrosis | A target that heals | Denies healing and turns it into damage, so it is worth nothing against something that never heals |

  

**A worked example of why this is not just flavour.** At difficulty tier 8 a Common enemy has about 3,238 effective health and a geared character deals about 2,363 damage a second, so that enemy lives about 1.4 seconds. Burn delivers 35 of its 100 in that time and poison delivers 28 of its 160. Against a Boss with about 40,048 effective health, which survives about 17 seconds, both deliver in full and poison's 160 beats burn's 100 outright — while bleed delivers 100 if the boss holds still and 200 if it moves all the time, so against a boss that keeps walking bleed beats poison. The ordering reverses between the two fights, which is the property being designed for.

  

**All six conditions are built.** Necrosis's healing denial is built, issue #920, ruled 2026-10-31: a carrier of Necrosis regains no health from any heal, whether regeneration, leech, a potion, a skill's heal or a creature's or a floor's, and what each heal would have restored is owed instead. Its mana and its energy shield are untouched. What is owed is the heal after the healing received multipliers, held to the room left under the carrier's healing ceiling. The total owed while the Necrosis held, which a refresh or a stronger Necrosis replacing it lets keep growing, is dealt as plain damage over time, one tick a second, over the 5 seconds after the Necrosis ends, whether it runs out, is cleansed or is ended any other way; a carrier that died first takes nothing more. Once it is being dealt, a cleanse does not remove it and a refresh of its applier's other damage over time does not lengthen it, because the denial has already happened and it deals exactly what was denied. **Bleed deals double while its target moves**, issue #2929, the owner, 2026-11-25: "Correction, bleeds still tick, their magnitude increases against moving targets though". Each tick asks for itself: it deals double when the movement sampler last saw the target moving, a knockback or a pull included, and its single figure otherwise, for the whole of its time. The rule is the same for a bleed on the player. What a bleed has left, which some effects deal at once, is counted at the single figure. The Masochist's converted damage, laid as a bleed by The Breaking Point, is never doubled: that bleed is damage already taken and deferred. Until 2026-12-23 a bleed ticked only while its target moved and stopped after 4 seconds of it (issue #918). `docs/DECISIONS.md` has the entry. Disease's spread on death is built, issue #919, on the project owner's answer of 2026-10-06: the 2 nearest enemies within 5 metres of the body, a count and a distance `docs/DECISIONS.md` records as a judgement. Void Splinter is built, under the project owner's answer on issue #915.

  

**Stun and Madness are the two effects whose scaling stops dead at their cap**, and that is deliberate. A madness lasts its 3 seconds however high the chance, the project owner's answer of 2026-12-22. Every other effect here rolls over into duration once its magnitude caps, so scaling never dies. A stun's magnitude IS its duration, so there is nothing to roll over into — and duration is the one thing that must not run away, because a stun as long as the 5 second immunity window would hold a target for ever. Past 3 seconds the extra chance really is wasted.

  

**Three seconds is not a new number.** It is the longest stun the design already contains: the Brute's Heart ten-piece set bonus, which is the most expensive thing in the game to assemble. A character reaching the same hold through 400% chance to stun has spent comparably. It also leaves a stunned target at least 2 seconds to act before the immunity window expires, which is the property the cap exists for.

  

**Cripple's slow caps below total** because a full stop is a stun, and stunning is a separate mechanic with its own counter in Crowd Control Resistance. **Weaken's reduction caps for the same reason**: an enemy that deals no damage is harmless, which is a stun by another name. **Shred stops at zero resistance** for the same reason armor penetration does: reducing a defence below nothing grants no bonus.

  

**Weaken and Wither are two different effects.** Weaken is applied by the player and lowers an enemy's damage. Wither is applied by an enemy to the player and lowers the player's movement and attack speed. Neither replaces the other, and Cripple is the player's equivalent of Wither.

  

**Cripple, Weaken, Shred and Madness have one affix each, a chance to apply, and no separate affix for magnitude or duration.** The six damage over time effects have three affixes: a chance to apply, a damage affix and a duration affix. The four weakening effects have one, and that is the design rather than a gap.

  

**For Cripple, Weaken and Shred, chance to apply is already all three levers. For Madness it is only the chance.** Chance above 100% becomes magnitude, and magnitude above the cap becomes duration, which is the rule the two tables above state. A madness has no magnitude and lasts its 3 seconds, so a chance to madden above 100% gives nothing. So one affix raises whichever of the three the build has not yet filled, in that order, and a second affix for magnitude would raise a number that is already capped.

  

**Measured 2026-08-05**, at the top affix tier on fully upgraded gear, with a one-handed weapon. Eleven pieces can carry a chance to apply, one each, for 165%. With a two-handed weapon the weapon's chance doubles, as every affix rolled on it does, and the same eleven pieces carry 180% (re-measured 2026-10-29, issue #1575). Cripple reaches its 80% cap at 267% and Weaken at 400%, so affixes alone reach 0.6 and 0.4 of the cap with a one-handed weapon and 0.68 and 0.45 with a two-handed one, and with either weapon one Cataclysmic gem takes Cripple past it, four take Weaken past it. A build that wants one of these effects fills its cap; a build that does not, does not. `sim/analyse_weakening_ailments.py` prints the working.

  

**This is not a claim that the four are as strong as the six**, or that one affix is priced correctly against three. It is a statement about levers: a magnitude affix and a duration affix would add no way to scale these effects that the chance affix does not already provide.

  

**The comparison games all do give their equivalents a second lever, and they have no rule like this one.** Path of Exile sells increased effect of Chill and of Withered; Diablo IV sells Crowd Control Duration on amulets. In those games a chance to apply stops paying at 100%, so a separate magnitude stat is the only way to keep scaling. Here it does not stop paying, which is why one stat does the work of three. `docs/DECISIONS.md` records the survey and what would reverse this.

  

**Necrosis no longer stacks.** Its earlier description had it stacking and reducing healing by 10% per stack, which the single-stack rule above rules out. It carries its whole effect in one application.

  

**And Necrosis no longer reduces healing by a percentage at all.** On 2026-08-24 the project owner replaced the 25% reduction, which magnitude could raise towards 100%, with total denial: the target receives no healing for the 10 seconds, and the denied amount is dealt as damage over the following 5 seconds. Because the denial is total from the first application there is nothing for magnitude to raise, so magnitude extends the duration instead, which is the same rule every other capped effect follows. The conversion is at one times the healing rather than double, so a build that leeches loses its recovery rather than being actively killed by it — a leech build cannot switch leech off, so double would leave it worse off than having no leech at all.

  

These figures may need tuning once the game is playable.

  

# **V. Skill System**

## **Skill Acquisition**

Skills in Cataclysm are not learned independently. They are determined entirely by the combination of weapon type and damage type on the player's weapon, and each one levels as it is used ("What a Skill Levels", below). Every weapon type paired with every damage type produces a unique set of six skills (one per non-basic slot). This design ensures that gear upgrades are never just stat checks — changing weapon types fundamentally changes the player's available kit.

  

**The basic attack is the seventh slot and it does not come from that matrix.** It comes from the weapon type alone, and it is stated on the Item Bases sheet beside that weapon's attack speed rather than on the Weapon Skills sheet. The reason is that it does not vary by damage type: the basic attack **is** weapon damage, so a Dagger swings the same distance whatever the blade is made of. Putting it in the matrix would mean 75 near-identical rows saying the same thing seven times over; putting it on the weapon means 13.

  

**Three consequences follow, and all three are intended.** A weapon whose damage type covers none of its skills — a War Wand, which the matrix has no rows for — still has a basic attack, because it still swings. The Shield has none, because it grants no attack damage and so has no hit to compose. And a fourteenth weapon type needs one entry rather than seven.

  

**WITH TWO WEAPONS HELD, THE PLAYER CHOOSES WHICH ONE'S BASIC ATTACK IS ON THE LEFT MOUSE BUTTON.** The skills page's Basic column lists the basic attack of each held weapon type that has one, and clicking one makes it the basic attack. The choice is a weapon type, so it means the same weapon in either hand, and it is kept when that weapon comes off: the basic attack falls back while it is off, and wearing the weapon again brings it back. With no choice, the basic attack is the first held weapon's **that has one**, so a Shield in the first hand and a Sword in the second swing the Sword. **The choice gives the basic attack's form and nothing else** -- its shape, its reach and its name. Its damage and its swing speed stay both weapons' blended, base damage summed and attack speed averaged, because a swing has no first weapon for it to belong to ("A hit's sub-type is the one every weapon actually swung agrees on", below). The sub-type is not the choice's to change either. Ruled 2026-12-03.

  

### **How far a basic attack reaches**

  

**Melee reach is 0.9 metres plus the weapon's length past the fist**, rounded to a 0.3 metre grid. The 0.9 is not a chosen number: it is this game's contact distance, the 0.42 metre player capsule plus a 0.48 metre baseline enemy body, and it is already the radius of Maul, Slam and Sunder — the three shortest-reaching of the seven designed enemy basic attacks. Path of Exile computes melee reach the same way, as the weapon's own range plus the character's hitbox radius, which is evidence the shape is right rather than only convenient.

  

**The arc is that weapon's designed Heavy arc, carried over unchanged**, because the arc is the animation and the reach is the power.

  

| Weapon | Shape | Reach | Arc |
| :-: | :-: | :-: | :-: |
| Dagger | Strike | 1.5 m | 60° |
| Fist | Strike | 1.5 m | 60° |
| Sword | Strike | 1.8 m | 90° |
| Axe | Strike | 1.8 m | 100° |
| Warhammer | Strike | 2.1 m | 80° |
| Greataxe | Strike | 2.4 m | 120° |
| Greatsword | Strike | 2.7 m | 140° |
| Whip | Strike | 3 m | 45° |
| Spear | Strike | 3.3 m | 40° |
| Staff | Projectile | 12 m | — |
| Wand | Projectile | 12 m | — |
| Crossbow | Projectile | 14 m | — |
| 2H Crossbow | Projectile | 14 m | — |

  

**Each melee reach is exactly 0.6 times that weapon's designed Heavy reach, for the eight melee weapons that had a designed Heavy to compare against.** That was not fitted — it fell out of the contact-distance rule above and was noticed afterwards, which is two independent derivations agreeing. Since the arc is unchanged, every melee basic attack covers 36% of its Heavy's area.

  

**The Spear's could not be checked that way and is a judgement**: it had no designed Heavy attack of any shape when its reach was chosen.

  

**The four ranged reaches are 12 and 14 metres since 2026-12-23** (issue [#2948](https://github.com/sdubois777/Cataclysm/issues/2948)); they were 7.2, 8.4, 10 and 12. From the middle of a 16:9 screen to its side edge is 8 metres, so a Staff's or a Wand's shot reaches 1.5 times that and a Crossbow's 1.75 times. Path of Exile and Diablo III let a basic shot fly about 1.8 times it. No basic attack reaches farther than 14 metres; four skills reach 15: Death Warrant, Whisper of Madness, Quarry and Subjugate. An enemy struck from beyond its own notice distance goes after the attacker ("How an enemy notices the player").

  

**A basic attack carries no riders.** No burn, no patch of ground, no stun, no knockback, and it hits one target. That is stricter than the enemy basic attacks, four of whose seven cap themselves at one target and one of which — the Hellhound's Maul — does set what it hits alight. The player's basic attack is held to the stricter rule because it is the 100% figure every other slot's percentage is measured against, so a rider on it would silently move all six of the others.

  

## **What a Skill Levels**

**A skill levels as it is used, up to level 20.** The project owner's ruling of 2026-11-19, after playing a level 1 character and finding that damage did not seem to scale: "I like the idea of skills leveling as you use them." Issue #2764. `UCataclysmSkillLevels` holds the numbers, and `sim/cataclysm_sim/skill_levels.py` the simulation's copy.

  

| Rule | What it is | Where it comes from |
| :-- | :-- | :-- |
| Earning | When a creature dies, its experience -- the same figure the character is granted -- is shared among the skills that hurt it, by the share of its health each removed. The character's own experience does not change | Dungeon Siege pays each hit "(damage / max_hitpoints) x exp_value"; paying at the death keeps the total to the kill's |
| The basic attack | Does not level, and earns nothing | The owner's ruling: the Damage Target and every affix are fitted to it |
| A level's price | A quarter of the character's own experience up to the character level Path of Exile pairs with that gem level: 1, 2, 4, 7, 11, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60, 64, 67, 70 | The pairing is Path of Exile's "Requires Level"; the quarter is a judgement, a skill dealing a quarter of a fight's damage keeping that pace |
| The cap | 20, and no higher than the level paired with the character's level; experience above it is kept | Path of Exile's gems, Diablo II's hard points and Last Epoch's default are all 20 |
| What a level does | Multiplies the skill's damage percentage by 1.0567: level 20 deals 2.85 times level 1 | Path of Exile's Cleave, 179.4% of base damage at gem level 1 to 511.2% at 20 |
| Where it applies | The skill's percentage multiplies the weapon part of the blow before the increases and the "more" multipliers, so the factor is in the base bucket | The three-bucket pipeline's base, as Path of Exile's skill percentage is |
| Its mana cost | Each level multiplies it by 1.0216, so level 20 costs about 1.5 times level 1. A first guess, to tune in play | The owner, 2026-12-02 (issue #3021): "as skills level their man costs should go up probably, but not in a flat manner because we still want them to be playable for players as they're leveling"; on 2026-12-21 the owner took the coordinating session's pick of about 1.5. Path of Exile's Cleave costs 7 mana at gem level 1 and 13 at 20 (poedb.tw). From 2026-11-21 until then the mana cost fell with the costs below |
| Its Fervour cost and its reserves | Each level multiplies its Fervour cost and what it reserves, for each thing it makes or as an aura, by 0.9642, so level 20 costs half of level 1; a reserve already held is re-priced when the skill levels. Cooldowns do not move | The owner's ruling of 2026-11-21 (issue #2802), "leveling the skill lowers the cost and increases the damage"; the curve is a judgement between Path of Exile's Enlighten Support and Diablo II's Teleport |
| Its ailments and minions | Multiplied by the skill's level too, read once when the ailment is laid, the minion summoned or the thrall taken: a burn, poison or bleed the skill applies, its minions' attacks and their explosions, and its thralls' blows. Void Splinter, a share of health, is credited and not multiplied. A burn a minion or a thrall sets is flat, not a share of the blow, so it takes the same factor itself, read when the minion was summoned or the thrall taken (issue #2784, ruled 2026-11-22); until then a minion's burn took none | The owner's ruling of 2026-11-19, "Yes, they scale too": Path of Exile's ground, minion and trap damage grow with gem level (poedb.tw: Caustic Arrow's ground 8.8 to 1,927 a second from gem 1 to 20) |

  

**IN THE FIRST DUNGEON A SKILL GAINS LITTLE, AND THAT IS THE GENRE'S PACE.** Measured on 2026-11-19 over Outpost dungeons of 5 to 8 floors, a character ends most of them at level 4 with its main skill at level 3, 11.7% more damage, while the floors' creatures' health rises about four times (`sim/analyse_opening.py`, section 7). The opening's damage growth comes from gear. Skill levels matter over tens of levels.

  

**WHAT EARNS A SKILL EXPERIENCE.** Everything the skill's own effects deal to a creature's health: its strikes, the projectiles it fires, an axe it throws, a zone's blast and its ground, the burns, poisons and bleeds it applies and its Void Splinter, its ailment's damage paid early, its tether's burn, and the casts of a gadget or trap that carries it, in and after their use. A skill's buried axe credits it at every leap. Summon Imp is credited with what its imps deal -- every imp it makes, a replacement or one made at a kill included; Subjugate with what its thralls' blows deal and the burns they lay. A Deployable skill is credited with what the machines it places deal -- Bolt Turret's turret, Ballista's ballista, Iron Fortress's ballistas and spike traps -- each blow on a creature sized by the skill's level when the machine was placed, as an imp's is by Summon Imp's at its summoning; a trap skill's trap is a trap that carries its skill. Damage a passive, a worn row or a set bonus adds on top -- a spread copy, an explosion when an ailment ends, a minion's or a thrall's explosion at its death, a Chorus repeat, retaliation -- credits nothing, nor does a minion no skill made (a risen imp, a Warhound, Tyrant's Minion), nor an ailment a thrall rolls from its own chances. **A SKILL IN EFFECT THAT DEALT A CREATURE NO DAMAGE EARNS A QUARTER OF ITS KILL** (the owner, 2026-12-03, issue #3030): at a creature's death, each skill that removed none of its health but was in effect -- an aura switched on, however long ago, or any other skill used in the 10 seconds before -- earns 0.25 of the kill's skill experience, raised by `skill_experience_gain` as every share is. A skill that removed health keeps its damage share and gets no quarter on top; the basic attack still earns nothing; a skill on the bar that was not used earns nothing. A level of such a skill raises its mana cost and lowers its Fervour cost and its reservation as any level does; it does not yet make the effect stronger.

  

**AN INCREASE TO SKILL EXPERIENCE GAIN RAISES EVERY SKILL'S SHARE ALIKE.** The stat `skill_experience_gain` multiplies a creature's experience before it is shared among the skills that hurt it, so it reaches every skill and not only one; increases to it add together, as every increase to one stat does. The character's own experience does not read it. The gem Of The Scholar, "Increases skill experience gain by 10%", rising to 90% at Cataclysmic rarity, writes it -- **but no gem acts until gems can be put in sockets (#46)**; the stat and the code that reads it are built now. Issue #2803, the project owner's request of 2026-11-21; the values are a judgement, and `docs/DECISIONS.md` has the sources.

  

**WHAT THE PLAYER SEES.** The skill bar shows each skill's level in its box's top left corner and a thin bar of the experience into it along the box's foot; the box's pop-up says it in words, "Level 3: 45.2%", or "Level 2: waits for character level 4". The skill choice screen names each skill with its level. A PLAY LOOP line says each skill level gained.

  

## **Weapon Types**

  - One-Handed: Sword, Dagger, Axe, Fist, Wand, Whip, Shield, Crossbow
  - Two-Handed: Greatsword, Greataxe, Spear, Staff, 2H Crossbow, Warhammer

There are three legal loadouts: one two-handed weapon, two one-handed weapons, or
a single one-handed weapon.

**A 200 point class capstone adds a fourth.** The Ravager's `Both Hands Full`
permits a two-handed weapon in each hand. It is the only way to hold two, it costs
the whole of the 200 point capstone tier, and reaching 200 of a 230 point budget
requires killing every unique Cataclysm boss once -- so a character that never
fights one tops out at 150 points and can never take it.

**The Shield is a one-handed weapon that grants no attack damage.** It is the one
weapon bought for something other than a hit: it carries block chance and armor
and no attack damage at all, and it has its own skills — Shield Bash, Shield
Charge, Shield Wall. A character holding a weapon and a Shield is dual wielding,
and gets the second weapon's affix slots and sockets while giving up the damage a
second weapon would have added.

**Every loadout gives the same 6 maximum gem sockets and the same Power Score.** A
two-handed weapon carries all six on its own; a one-handed weapon carries three,
so two of them make six. What the hands hold counts as **one equipped piece** for
Power Score whatever the loadout, so none is worth free Power Score.

**The capstone loadout deliberately does not, and that is what makes it worth 200
points.** Two two-handed weapons carry 12 sockets, and eight affix slots at the
two-handed multiplier of 2, so 16 effective affix value against every other
loadout's 8, and double the base weapon damage. What the hands hold still counts
as one equipped piece, so a character carrying two two-handers holds power its
Power Score does not count, and the empire layer uses that rating to decide what
a player survives. Nothing else in the game grants it and the 200 points are the
whole price: no further mechanical penalty applies.

**A held weapon that grants no attack damage contributes nothing to the basic
attack** — neither damage nor swing rate. That is a rule about the item's stats
rather than about a category, so it needs no exception written for the Shield and
would cover any future weapon of the same kind.

**One rule here changed on 2026-08-15: a single one-handed weapon is now a legal
loadout.** This document used to say a player equips either one two-handed weapon
or two one-handed weapons, with nothing in between.

The Shield was briefly moved out of the weapons and given its own offhand
category on the same day, and then moved back. Calling it a weapon that grants no
attack damage says everything the offhand category said, and it costs no extra
rule: the sockets, the Power Score piece count and the affix slots all follow from
it being a one-handed weapon rather than needing a clause of their own.

### **Dual Wielding and Damage Types**

A single weapon can carry more than one damage type. What the player has access to
is determined by the set of damage types across **all** equipped weapons, not by
either weapon alone.

  - Every damage type present unlocks that type's three class passive trees. Four
    damage types across the player's weapons unlocks 12 classes.
  - Each weapon also unlocks the skills of its own weapon type paired with each
    damage type that weapon carries. A damage type on one weapon does not unlock
    skills for the other weapon's type (chosen by the project owner on
    2026-12-03; see Skill Slots).
  - The player does not receive a button for every available skill. They choose
    from the available pool and assign chosen skills to slots.

This is why dual wielding matters beyond raw damage: it is the primary route to
multiclassing, because it is how a player carries more damage types at once.

  

## **Damage Types and Skill Availability**

Not all damage types are available on all weapons. Damage type availability is tied to thematic fit:

  

| Damage Type | Available Weapon Types |
| :-: | :-: |
| War | Sword, Greatsword, Dagger, Axe, Greataxe, Spear, Fist, Shield, Crossbow, 2H Crossbow, Warhammer, Whip |
| Demonic | Sword, Greatsword, Dagger, Axe, Greataxe, Spear, Fist, Whip, Warhammer, Wand, Staff |
| Death | Sword, Greatsword, Dagger, Greataxe, Spear, Fist, Whip, Crossbow, Wand, Staff |
| Pestilence | Sword, Dagger, Spear, Fist, Whip, Crossbow, 2H Crossbow, Wand, Staff |
| Famine | Sword, Dagger, Axe, Fist, Whip, Warhammer, Wand, Staff |
| Celestial | Sword, Greatsword, Spear, Shield, Crossbow, Warhammer, Wand, Staff |
| Chaos | All weapon types (chaos is unpredictable) |
| Void | Greatsword, Dagger, Spear, Fist, Whip, Warhammer, Wand, Staff |

  

Each list is set by what the damage type's three classes need to function. Void is
the most restricted at 8 weapons because it is the least physical type; Chaos is
unrestricted because the Chaos Shaper changes form based on weapon type. Wand and
Staff are excluded from War, which has no caster build.

Death gained the one-handed Crossbow on 2026-11-24 (issue #2885), a judgement of the
coordinating session under the project owner's delegation: a crossbow beside a dagger
gives the Shadow a ranged option while it moves, and the Soul Collector's siphon works
at range. The two-handed Crossbow stays off Death; it is War's slow siege weapon, and
the Necromancer's raises are already on the two-handed Greatsword, Greataxe and Staff.

**A weapon drops with, and the forge adds, only a damage type that has skills written
for that weapon type.** The table is what the design allows, and many of its pairings
have no skills yet; one of those on a weapon gave its holder nothing to use. A pairing
joins the drops and the forge when its skills are written, and character creation
follows the same rule. A weapon that already carries such a damage type keeps it.

  

Every one of the 24 classes has at least two weapons available to it under this
table, and no weapon is unused by every damage type.

  

## **War Skill Examples**

The following is a sample of War damage type skills across weapon types to illustrate the breadth and distinctiveness of the skill system:

  

| Weapon | Skill | Description |
| :-: | :-: | :-: |
| Warhammer / Heavy | Earthquake | Slam into the ground, shockwave in 6m radius, knocks down enemies, reduces armor, leaves damaging fissure. |
| Dagger / Special | Proximity Mine | Place a concealed mine that arms in 0.5s and detonates on trigger for heavy damage in a 3m blast with bleed. |
| Spear / Special | Ballista | Deploy a ballista that fires at the furthest enemy in 15m every 2.1 seconds, dealing enormous damage and pinning targets. |
| Crossbow / Special | Bolt Turret | Fire a bolt into the ground that deploys a turret firing at nearby enemies every 1.6s with bleed on each hit. |
| Shield / Ultimate | Fortress | Become immovable for 5 seconds. 60% damage reduction. Reflect 500% of blocked damage. Allies within 6m take 30% less damage. |
| Whip / Ultimate | Whirlwind of Steel | Spin the whip for 4 seconds, lashing every enemy within 7m 9 times for 200% weapon damage. Each lash applies bleed and Cripples by 30%. |
| Greataxe / Ultimate | Annihilator | Spin for 3 seconds, striking all within 3.5m 7 times for 150% weapon damage, applying bleed and removing 5% armor each time. Final hit 300% weapon damage. |
| All / Aura | Blood and Iron | Martial dominance aura in 10m. Enemies: -10% armor, -15% move speed. You and allies: cannot be slowed, +15% move speed. Reserves mana while on. |

  

## **Demonic Skill Examples**

Demonic is the vertical slice's damage type, and **all eleven of the weapon types it can roll on are now designed**: Greataxe, Fist and Staff for the three Demonic classes, plus Sword, Greatsword, Dagger, Axe, Spear, Wand, Whip and Warhammer. That is 56 rows. The slice ships the first three, one for each class: Greataxe for the Ravager, Fist for the Masochist, and Staff for the Ritualist. Greataxe and Fist reuse the War animation sets for the same weapon and slot, so the Staff is the only new set the slice buys.

  

Every skill below applies burn, which is Demonic's damage over time effect in the same way bleed is War's.

  

| Weapon | Skill | Description |
| :-: | :-: | :-: |
| Greataxe / Heavy | Molten Cleave | Horizontal arc across a wide cone, setting each enemy alight and dragging a line of molten slag that burns for 6s. |
| Greataxe / Ultimate | Pyroclasm | Spin 3s, striking all within 3.5m 7 times for 150% weapon damage, setting every enemy alight and leaving 5m of burning ground for 8s. Final hit 300% weapon damage. |
| Fist / Heavy | Searing Hook | Burning hook, 4m knockback, sets alight. Deals 1% increased damage per 1% of maximum health missing. |
| Fist / Support | Martyr's Ember | For 10s, store 40% of all damage taken and spend it as bonus fire damage on your hits. Store capped at 200% weapon damage. |
| Fist / Ultimate | Living Pyre | Burn for 6s, immune to stun, slow and knockback. Enemies within 4m set alight. Each hit taken raises pyre damage 8% and returns 25% of it as health. |
| Staff / Special | Summon Imp | Summon a lesser imp for 20s that sets what it hits alight. Each reserves 10 Fervour while it is out, and as many stand as the pool holds. |
| Staff / Support | Quarry | Mark an enemy for 12s. Everything you command attacks it, +30% attack speed. The mark jumps to the nearest enemy on its death. |
| Staff / Ultimate | Subjugate | 300% weapon damage; if the blow leaves the target below half health it is taken permanently. The blow never kills a target Subjugate could take -- one that is not a boss, not unable to be hurt, not already the player's, with room in the Fervour pool for it: a blow that would kill it leaves it at 1 health, below half, so it is taken (the owner's ruling of 2026-11-22, issue #2856: "ok, well it should still take them even if it would kill"). Anything else the blow can kill as before. A pool with no room for the thrall releases the oldest minions and thralls the player holds until it has some (the owner's ruling of 2026-11-24, "Replace the oldest"), and such a target is held at 1 health too. A thrall is built from its own kind and rarity at the player's level, not the floor's (issue #2868; see "A creature taken by Subjugate is raised by its commander's level too" under the eight shapes). Costs 30 Fervour to cast, where every other Ultimate costs 50 (the owner's ruling of 2026-11-21, issue #2801). A Common thrall reserves 30 Fervour, an Elite 45, a Legendary 60 and a Herald 90 (the owner's ruling of 2026-11-24, "Reserve grows with rarity"). Bosses cannot be taken. A thrall sets alight what it strikes: every blow it lands on a creature, not evaded, lays the burn a summoned imp's swing lays, grown by Subjugate's level at the take and credited to Subjugate (issue #2784). |
| All / Aura | Conflagration | Hellfire aura in 4m. Enemies take 10% weapon damage a second, burn continuously and lose 15% Demonic resistance. A burning enemy dying in it passes its burn to the nearest other enemy within 4m. Reserves mana while on. |

  

## **How a Skill Behaves: the Eight Shapes**

A skill is a row in the Weapon Skills sheet, not a piece of code. Two columns decide what it does: **Shape** names which of eight shared behaviours runs it, and **Shape Params** carries that behaviour's numbers as `Key=Value` pairs. Adding a skill of an existing shape is a workbook edit and needs no programming at all.

  

The full weapon-and-damage-type matrix is 398 rows. Building each skill by hand would make the other 382 unaffordable once the first sixteen were done, which is why the shapes are shared.

  

| Shape | What it does | Numbers it reads |
| :-: | :-: | :-: |
| Strike | Hits everything in a cone or ring around the caster. An angle of 360 is a ring. An enemy is in the cone when any part of its body is, so a narrow swing reaches a creature beside the character; its centre must still be within the radius, which is the reach. With a duration and an interval it repeats, which is what a spin is. With `StrikesAgainAfter` the same blow lands once more, that many seconds later, where the first one was struck. With `LifeLeech` that percent of the damage the blow deals comes back to its user as life leech, beside the leech the user already has. With `SilenceSeconds` each enemy the blow lands on is silenced for that long. With `PullsToFarthest=1` its pull drags what the blow landed on to where the farthest of them stood instead of to the caster, and that one stays. With `BlockedDamageWithin` each blow also deals the largest amount its user blocked in that many seconds, which no increase and no critical strike raises; a cast that deals only a share of the damage adds the same share of it. With `PlacesTrap=1` it is laid as a trap; `LaidAhead` lays that trap so many metres ahead, and `LaidAsWire=1` makes it a line across the aim, `TriggerRadius` to each side, set off by an enemy that stands on it or crosses it. | Radius, Angle, MaxTargets, Duration, Interval, StrikesAgainAfter, LifeLeech, SilenceSeconds, PullsToFarthest, BlockedDamageWithin |
| Projectile | Sends something out toward where the player is aiming. One that flies straight goes its whole range along the aim, wherever the cursor stands, unless it strikes something first (the owner, 2026-12-02); a lob, a beam with no speed, a trap, a delayed cast and a placed area (`LandsAtAim=1`) end at the aimed point. One that pierces hits what it passes along its line; one that does not hits in a radius where it stops. Pierce is how many enemies it passes through, so `Pierce=N` strikes N+1 and stops in the last, and `Pierce=0` strikes one (the owner, 2026-12-06, issue #3206). A pull drags what it strikes to the caster, or to the point the area lands on with `PullsToLandingPoint=1`; with `PullsAtDelayStart=1` too, it does so as a delayed cast begins and the landing pulls nobody again. One that flies with `PullsNeighboursWithin` drags the enemies near the one it lands on to that one, which its own pull leaves where it is. One that pierces, with `MoreDamagePer` and `ScalingSource=Pierced`, deals each enemy that percent more for every enemy it has already landed on, counting five at most. | Range, Radius, Pierce, Returns, Speed, LandsAtAim, PullsToLandingPoint, PullsAtDelayStart, PullsNeighboursWithin |
| Self Buff | Grants the caster an effect for a duration. With `EveryBlow=1` it lays its effects on what the caster's blows hit while it runs, `PullsNeighboursWithin` makes each of those blows drag the enemies near the one struck toward it, and `KillsBelowPercent` makes each of them kill an enemy it leaves below that percent of its health, a boss excepted. With `HitsAgainPercent` and `HitsAgainAfter` every hit the caster lands while it runs comes again, once, that many seconds later for that percent of its damage. | Duration, Radius, EveryBlow, PullsNeighboursWithin, KillsBelowPercent, HitsAgainPercent, HitsAgainAfter |
| Movement | Moves the caster. A leap hits where it lands, 0.3 seconds after the press when a player's own body makes it and sooner with attack speed (2026-12-23), a charge hits everything on the way, as it passes when it states a `Duration` and otherwise as it arrives, which a player's own body does 0.3 seconds after the press as well (2026-12-23), a blink hits at both ends and nothing between. With `PassesThroughEnemies=1` a charge is not stopped by enemies, and one that needs an enemy to go to runs on past it to its full range; a `Drag` takes that enemy along, and a boss, or an enemy that cannot be moved, stops it. The same holds for a charge to the aim that states a `Drag` and a `MaxTargets`: it takes along the first it reaches. With `GroundAtStartOnly=1` a blink burns only the ground where it began. With `PullsToStart=1` a blink's pull drags what it strikes to the place the move began. With `SilenceSeconds` each enemy its blow lands on is silenced for that long. With `TakesEnemiesAlong=1` a blink takes the enemies within its radius of the place it began along and sets them down around the place it ends, and its blow then strikes them there; a boss, and an enemy for whom there is no free spot in sight of that place, stays where it stood. With `SwapsWithEnemy=1` a swap is with the enemy nearest the aim, never a boss, and strikes it alone. `Mode=Inside` hides the caster inside that enemy, a boss too, while the key is held; they come out behind it, and it takes `MinDamagePercent` rising to `MaxDamagePercent` at the full `Duration`, always as from behind. Others within `Radius` take the skill's own damage. With `StunRadius` only enemies that near to where the move ends are stunned, and with `StunTargets` only the enemy the move was aimed at, when it stands that near; aimed at the ground or at a wall it stuns nobody. | Mode, Range, Radius, PassesThroughEnemies, GroundAtStartOnly, PullsToStart, SilenceSeconds, TakesEnemiesAlong, SwapsWithEnemy, MinDamagePercent, MaxDamagePercent, StunRadius, StunTargets |
| Summon | Spawns minions that fight for the caster. They walk to the enemy. With a duration and an interval it spawns over time and collapses at the end, which is what a rift is. | Range, Radius, Count, MaxActive, Duration, Interval, Minions |
| Deployable | Places machines that stay where they are put. A turret, a ballista, a spike trap. `HealthPercent` raises what it deploys above that type's own health, which is how Iron Fortress gives its gadgets 50% more. With `RingRadius` they stand evenly round the caster at that distance, the first kind in front. With `ForcedMovement=Pin` their blows pin what they strike. | Range, Radius, Count, MaxActive, Duration, Interval, Minions, HealthPercent, RingRadius |
| Aura | A radius around the caster. Held as a toggle when it has no duration, and timed when it has one. It deals damage only when its row states a Damage Percent. | Radius, Duration, Interval |
| Debuff | Applies a named effect to enemies within range, nearest the cursor first, without necessarily damaging them. With `FearSeconds` each enemy it lands on runs from the caster for that long, a boss excepted. | Range, Radius, MaxTargets, Duration, FearSeconds |

  

**A burning patch of ground is a rider, not a shape.** Eight of the sixteen slice skills leave one behind on top of whatever else they do: Molten Cleave drags a line of slag, Emberhurl leaves its flight path burning, Infernal Plunge leaves a pool of lava. Any shape may carry `GroundRadius`, `GroundDuration` and `GroundPercent`. Seven other riders work the same way: `GroundHitsAllies` makes that ground burn everything standing in it whatever side it is on, `Burn` sets what the skill hits alight, `Effect` names a status effect from the Buffs, Debuffs or DoTs sheets, `StunSeconds` is how long a stun lasts, `Knockback` is how many metres the skill pushes what it hits away from the caster, `FinalHitPercent` is a closing blow at the end of something that repeats, and `HealthCostPercent` is a cost in health rather than mana. One more says where a Strike's ground goes: `GroundAcrossArc` lays it as a line from one end of the swing's arc to the other, at its reach, with `GroundRadius` either side of the line, instead of a patch at the caster's feet. Molten Cleave states it, because its sentence says the arc drags a line of slag (added 2026-12-18). And one makes the ground move enemies: `GroundPullSpeed` is how many metres a second the ground draws whoever stands in it toward its centre (added 2026-12-21 for the Void Staff's Gravity Well; the Void Spear's Axis states it too).

  

**`Knockback` became a rider on 2026-08-15 and was a parameter of `Strike` alone before that.** Displacement is not specific to one kind of skill — a strike, a leap, a charge and an enemy slam can all shove — and while it belonged to one shape, Shockwave Leap knocked back in its description and had no way to say so in its data, because it is a Movement skill. Two of the three enemy abilities that will displace the player are charges, so they were blocked by the same thing. That is the same argument that made a burning patch of ground a rider rather than a shape of its own.

  

**A charge runs along the ground, and the ground decides where it can go.** It follows the floor under it, up or down any slope a character could walk, and up any single step no taller than one a character could step up onto while walking. Ground higher than that stops it, which is the same rule that stops it at a wall: a crate in the lane ends a charge at the crate, and a kerb does not. Where the ground falls away faster than it could be walked down, the charge descends at the steepest angle it could have walked, so a charge that reaches a ledge runs down to the floor below rather than dropping to it in one frame or carrying on through the air. The steepest walkable slope and the tallest single step are the engine's own two figures for walking, so a charge and a walk agree about the ground rather than each carrying its own numbers. `docs/DECISIONS.md` records the two questions this settled.

  

**Standing in burning ground for its whole life costs one hit of the skill that left it.** That is what `GroundPercent` states: the percent of the skill's damage the ground deals per second, which is 100 divided by `GroundDuration`. A 10 second Ultimate patch deals 10% per second, a 3 second Movement patch 33.3%, and both add up to one hit for a target that never leaves.

  

**The rule exists so that burning ground is area denial rather than a second damage source.** Two consequences follow, and both are the point. A longer-lasting patch is not automatically a bigger one, so duration is a positioning choice rather than a damage multiplier — otherwise the Ultimates, which already have the largest radii and the longest durations, would gain the most from it twice over. And burning ground cannot become a build's primary damage, which is deliberate: `Burn` is already this game's fire damage-over-time path and it does not need a second one. `docs/DECISIONS.md` records what that forecloses.

  

**`GroundHitsAllies` is off unless a skill sets it, and NOTHING sets it.** Burning ground hurts only the caster's enemies, which is what every one of the eight player skills that leaves some wants and, since 2026-08-20, what every creature does too: **a creature does not burn itself or its own side**, set by the project owner as a general rule. The Hellhound's fire trail and the Gatekeeper's Soulfall both carried this rider until then and neither does now. The word is kept in the vocabulary rather than deleted, so the option is on the record as considered and rejected; `docs/DECISIONS.md` carries what the reversal cost.

  

**Every minion type has its own stats.** A minion is not a percentage of its summoner. Each named type — a lesser imp, a mote of living fire, a bolt turret, a ballista, a spike trap — carries its own health, damage per hit, attack interval, movement speed, reach and threat weight. Two skills that produce the same creature produce the same stats, and one skill that produces two kinds of creature produces two stat blocks.

  

**What you summon strikes or shoots for the first time when it has finished rising or unfolding, and its time begins then.** Ruled 2026-12-23. A Barrow Guard needs 0.9 seconds, a Husk 0.8 (0.6 when a rule raises it), a Bone Reaper 1.2, a Skeletal Mage 0.8, a Ballista 0.44 and a Bolt Turret 0.42. Until then it neither walks nor strikes, and nothing can order it to. A summon with a limited life lives as much longer, so it deals what it always dealt. One put back by a save acts at once, and a skill or enchantment whose own text says that what it places is ready at once keeps its text. The rule is for minions and war machines that fight by themselves: a gadget that casts one of your own skills, and a trap, keep their own times.

**A minion reaches its summoner through exactly three channels, and nothing else crosses.**

  

| What a minion takes from its summoner | How |
| :-: | :-: |
| Its side | Everything the summoner is hostile to, it is hostile to |
| Its base health and base damage | The type's own base, raised by the summoner's **level** |
| Increased damage | One **primary attribute**, declared by the minion type |

  

**Everything else is blocked unless a modifier says "minion".** A minion does not take the summoner's weapon damage, flat added damage, attack speed, critical strike chance or multiplier, penetration, armour, evasion, block, resistances, energy shield, leech, movement speed, cooldown reduction, area of effect, magic find, chance to apply an ailment, damage over time, or increased damage against a type of enemy. If a modifier does not name minions, it does not reach one.

  

**The Ritualist's Conduit keystone does not open that list; it makes a minion's blow count as yours.** "Damage dealt by your minions counts as damage you dealt, for every effect of yours that asks." The project owner ruled on 2026-12-20 that every on-hit and on-kill effect you have fires for it ("any on kill effects you have should be triggered by conduit"), matched by what the blow is: an imp's swing is a melee hit, a turret's bolt a ranged one, an explosion an area one. An enemy you have taken is one of your minions here: its hits set off the same effects. Your chance to apply an ailment counts as on-hit, so under Conduit it is added to the minion's own roll on the blow, and an ailment that lands is yours, priced from your damage over time stats. Your leech counts as on-hit too, and "it shouldn't heal you, it should heal your minions": your life and energy shield leech are paid to the minion, and your mana leech to nothing. The minion's damage itself is still priced as the list above says.

  

**A minion's chance to apply an ailment is a stat that names minions, one per ailment.** `minion_bleed_chance`, `minion_poison_chance`, `minion_disease_chance`, `minion_void_splinter_chance`, `minion_necrosis_chance`, `minion_burn_chance`, `minion_madness_chance`, `minion_cripple_chance`, `minion_weaken_chance`, `minion_shred_chance` and `minion_stun_chance`, each the player's own chance stat with "minion_" in front (issue #3184). They are the summoner's stats, read with the minion's own tags, so one can be scoped to creatures, to machines or to one family. The summoner's own chances still do not reach a minion, as the paragraph above says.

  

**The chance is rolled where the minion's blow lands, and the minion applies the ailment.** The rules a player's blow follows hold: the blow must land more than nought on a living target, a bleed needs health reached, and a chance at or above 100 is not rolled, the part above 100 becoming magnitude. A damage over time laid this way is priced as the summoned Imp's burn is: the ailment's own flat figure times the magnitude, times the summoning skill's level factor on a creature, and not scaled by the summoner's or the minion's damage over time stats. Each tick credits the skill that summoned the minion. This covers summoned creatures, deployed machines and **creatures taken by Subjugate**: a thrall's landed blow rolls its commander's minion chances, priced with the thrall's own level factor and credited to Subjugate, as the thrall's own burn is (2026-12-06; until then a thrall's blow rolled none).

  

**What grants them.** Three item suffixes and two Necromancer passive nodes, all from 2026-12-06. The project owner: "Yes to the minion affixes", and of the two nodes, which until then laid Necrosis through the summoner: "oh, yeah those should be moved to minion chance".

| Source | Stat | Value | Where |
| :-- | :-- | :-- | :-- |
| Flat minion chance to bleed ("of the Hound") | `minion_bleed_chance` | 5 to 25, in seven tiers of three whole points: T1 5–7 up to T7 23–25 | Suffix on Gloves, Necklace, Relic, Ring and Weapon |
| Flat minion chance to burn ("of the Imp") | `minion_burn_chance` | The same | The same |
| Flat minion chance to necrose ("of the Ghoul") | `minion_necrosis_chance` | The same | The same |
| Cold Hands (Necromancer) | `minion_necrosis_chance` | 4 a point, 40 at its 10 points | Passive node |
| Grave Cold (Necromancer keystone) | `minion_necrosis_chance` | 100: every hit a minion lands inflicts Necrosis. Its 15% more minion damage against enemies with Necrosis is unchanged | Passive node |

The suffixes roll on the five slots the minion attack speed suffix rolls on. **Their bands are +0 figures**, as every affix's tier ranges are, so a +10 piece gives 2.5 times them: the top tier reads about 58 to 63 at +10. That is about 1.7 times the player's own chance to bleed suffix (tier 7 is 14 to 15 at +0) at every upgrade level, and within Last Epoch's range for its minion chance to bleed affix (+52 to 62% at its tier 5 on a helmet). The band is a placeholder, to be tuned in play. Holding Cold Hands at 10 points and Grave Cold gives 140, so every hit lays Necrosis at 1.4 times its figure.


  

**The summoner's level is the floor and gear cannot touch it.** It is what keeps a minion useful for a player who has found no minion gear at all, and because no affix, enchantment, gem or passive can raise it, it can never be counted twice.

  

**A creature taken by Subjugate is raised by its commander's level too, from its own kind and rarity, and the floor it was taken on stops mattering.** The project owner's ruling of 2026-11-24 (issue #2868): "Shouldn't minions scale based off your stats? Like not 1 for 1, but if A has 100 health, and B has 500 health, and minion health scales at like 2x per your level, A would have 200 health and B would have 1000 health. That's how I envision the scaling I think. Same with damage and such, but obviously more thought out and balanced than that". At the take, a thrall's health, damage and armour are built again: a summoned Imp's health and blow at the commander's level, times the multiple the enemy archetype table makes the creature's kind of an Imp, then times its rarity's scale from Common and any modifiers it carries, and then the commander's minion health. So a taken Common Imp is a summoned Imp, a taken Common Brute has 6.3 times an Imp's health and 3.9 times its blow, a taken Herald Brute 39.8 and 10.7 times, at every level, and all of them grow as the summoned Imp does: its health by 45% of its base a level and its blow by 100%. Armour keeps the proportion to health the kind has on a floor. The figures are fixed at the take, as a summoned minion's are at its summoning. A creature of no designed kind keeps its own figures. `docs/DECISIONS.md` has the research and the table at levels 1, 10 and 50.

  

### **How fast a minion walks**

**Every minion the player commands walks at 1.25 times the player's walking speed now.** The project owner's ruling of 2026-11-20 (issue #2793): "Your minions movespeed should be equal to 1.25 of your own. That way they actually keep up." It covers every summoned creature and every thrall, and it is the pace itself rather than a floor: a creature that walks faster on its own, such as a Hellhound or an Imp taken by Subjugate, is slowed to it, and so is a Mote. It follows the player's speed as buffs and slows change it. A thrall's own hastes and slows still apply on top of it. A deployed machine stays where it is put. **Within 3 metres of the place it is walking to, while that place moves, it walks at the player's own speed instead** (issue #3023), and no haste of its own takes it above that there: a faster minion caught the player up, stopped, and set off again when the player had gone on, over and over. A slow still slows it. Farther off it walks at 1.25 times the player's speed again.

### **How a minion follows**

**While the player moves, every minion and thrall the player commands walks ahead of the player, toward the cursor.** The project owner, 2026-12-02: "They never move ahead of you to clear the way so you end up stopping and waiting for them to get close enough to aggro on what's ahead"; the owner chose "Lead toward cursor". The point they walk to is 6 metres from the player toward the cursor, or the cursor itself when it is nearer; with the cursor over nothing, or within a metre of the player, it is 6 metres along the player's walk. It stays on ground the minions can walk to, and each minion walks to a place of its own round it, up to 3 metres to either side and 1.5 metres along the way, so that they do not run as one lump. "Moving" is walking faster than half the player's walking speed, or travelling by blinks and dashes as the leash measures it (issue #3039), so a player chaining blinks is followed ahead too. The cursor decides only where they walk, not what they attack: what a minion or thrall attacks is chosen by threat (the next paragraph). When the player stands, the minions gather within 3 metres of the player, as before; while the player walks, a minion that is as near as that walks on beside the player instead of stopping, unless the player is walking toward it, when it waits. A minion walking back on the leash walks to the player, not ahead. A deployed machine, a monster's minions and a taken Gatekeeper's Imps are not led. Last Epoch made the same change in its Season 3, minions running in front of the player toward the mouse; `docs/DECISIONS.md` has the research and the figures, which are judgements.

**What a minion or thrall the player commands attacks is chosen by threat, and each picks its own enemy.** The project owner, 2027-01-01: "they move in a herd and they all attack the same thing at all times. Even if I just summon something and there's enemies near me, it goes and attacks with the rest that were already out." These rules are asked in this order. **First, a taunt and a Quarry order**, which every minion obeys; a gadget or trap follows its own targeting rows and none of what follows. **Second, every enemy that hit the player is answered by its nearest few.** The owner, 2026-12-18: "I think it should be if an enemy hits you they instantly come back to kill it." A blow counts landed, blocked or evaded, and a tick of damage over time does not; the enemy counts for 4 seconds after its last blow, while it lives and stands within 20 metres of the player. A minion that has one of them keeps it, and any other takes the nearest to itself that has room. **Third, threat.** Each enemy builds threat against the player (a blow on the player 10, an attack begun at the player 5, standing within 4 metres of the player 2 a second), which every minion shares, and against a minion (a blow on it 4, an attack begun at it 2), which that minion alone holds, for at most 8 enemies; no minion defends another. Threat halves every 3 seconds. From the totals comes a lean from 0 to 1: 0 with nothing happening, toward a half while only that minion is under attack, toward 1 while the player is. At 1 a minion attacks the enemy that most threatens the player; at a half, the one that most threatens that minion; at 0, its own pick; and between them a blend of the two neighbouring choices, in which its present target counts 1.25 times. **Its own pick is the enemy nearest to itself**, of those within 4 metres of the player; with none there, while the player walks, of those within 10 metres of a point 6 metres along the player's movement (not the cursor); with none, of those within its notice of the player; and with none, of those within its notice of itself, except while the player travels by blinks and dashes. It keeps its pick while that one is there, unless somebody stands within 4 metres of the player and its own does not, or it has still to walk to its own and another is nearer by a fifth. **Only as many go for one enemy as it takes:** 3 for a Common, 4 for an Elite, 6 for a Legendary, 9 for a Herald, and no limit for a Boss. The nearest have the places, and one that has a place counts 2 metres nearer than it stands. A minion may always fight what strikes it, and with every enemy full they go as if there were room, so nobody stands idle. The Necromancer's Guard the Master works through threat: enemies that hit a player holding it build twice the threat (blows only, at any point in the node), its minions keep after an enemy that hit the player for 8 seconds rather than 4, and they deal 3% increased damage per point to every enemy with threat against the player. Every number is a play-test value; `docs/DECISIONS.md` has the rulings.

### **What a minion's body blocks**

**The player and everything the player commands walk through each other, and a monster still blocks both.** The project owner's play-test of 2026-11-23 (issue #2861): "There shouldn't be collision between player and minions." It covers every summoned minion, every deployed machine and every thrall, and a thrall's body changes with its side: once taken it passes through the player, and were it ever given back it would block the player again. Demonic Guide's guide passes through the player and the player's minions too, and since the owner's ruling of 2026-12-02 ("It should also be able to phase through you/minion/enemies/etc.") through monsters as well, both ways: nothing blocks the guide and the guide blocks nothing. A monster blocks every other one of them and every one of them blocks a monster, so minions still hold a line. **Two of the player's minions still block each other**, a judgement: Path of Exile 2 keeps that collision while letting the summoner through, and the owner asked about the player alone. `docs/DECISIONS.md` has the sources.



### **Which attribute a minion scales from**

**The attribute is chosen per minion type, not once for all minions**, which is
what "declared by the minion type" in the table above means. A summoned creature
and a deployed machine are not the same kind of thing and do not answer to the
same part of a character.

  

| Minion family | Types | Attribute |
| :-- | :-- | :-- |
| Summoned creatures | Lesser imp, mote of living fire | **Spirit** |
| Deployed machines | Bolt turret, ballista, spike trap | **Agility** |

  

**Each grants 1.0% increased minion damage per point**, so 100 points doubles it.
That figure is derived rather than picked: this document already establishes that
100 points of Efficacy multiply damage over time output by 2.0 and 100 points of
Ferocity multiply a direct hit by about 1.56, so an attribute at 100 points
belongs between those. Minion damage sits at the top of that band because it has
no critical strike layer to compound with — a minion takes neither the summoner's
critical strike chance nor its multiplier.

  

**Both were chosen by the same test, and it is not "which attribute feels
right".** It is whether the attribute's existing stats *multiply* the new one.
Spirit drives maximum energy shield and energy shield regeneration, both purely
defensive. Agility drives movement speed and evasion, and a deployable does not
move at all. Neither pairing compounds, so a point spent buys one thing.

  

**Efficacy was rejected for failing that test.** It already gives a summoner
cooldown reduction, which raises how often minions are summoned, and minion damage
would have been a second gain on the same build. Its area of effect is not a gain
here: the paragraph opening "Everything else is blocked unless a modifier says
"minion"" keeps it from reaching a minion, so an imp's death explosion keeps the
radius its summoning skill states, unless a modifier that names minions says
otherwise, as A Second Self does for the minion it chooses. Ferocity fails it too:
critical strike chance and multiplier would compound the moment minions were ever
allowed to critically strike.

  

**A minion build gets its scaling from defensive and mobility slots, and that is
the archetype's cost rather than an oversight.** An attribute's affix rolls on the
slots matching the stats it drives, so Spirit and Agility both roll on slots that
would otherwise have kept the player alive or moving. A minion build spends them
on the army instead. That is the same trade minion health makes, and it is why
neither slot list is being widened: widening them would hand every energy shield
and evasion build new offensive slots to serve six skills.

  

**One enchantment is the named exception, and it is the model for any future one.** "Summoned minions inherit 10%-25% of your armor and resistances" already exists. Inheritance beyond the three channels above exists **only** where an enchantment says so by name. A blanket rule with no exception would contradict the enchantment table on the day it was written.

  

**Minion count has no cap, and gear changes how many a pool holds only through enchantments on the reserve. It is never an affix.** Nothing that reserves the class resource has a count cap: the reserve is the limit, as the paragraph on reserves earlier in this document states (issue #2787, the owner's ruling of 2026-11-20). So no enchantment raises a count. The one that did now lowers the reserve instead, "Your minions reserve 15%-30% reduced Fervour", at weight 2, and the drawback "Your minions reserve 25%-65% increased Fervour" raises it. The unique-per-character rule means each can appear once across all equipped gear. They stay out of the affix table for the reason count was kept out of it: an affix has seven tiers and can appear on several pieces, and a modifier that does not tolerate that range belongs in the enchantment table. How many minions a pool holds tolerates it least of all -- there are eight ring slots, so a "+1 minion" suffix would have been eight from rings alone -- and it multiplies every other minion investment at once, because damage, effective health and rider uptime all scale with how many minions are alive.

  

**There used to be two count enchantments and the rarer one was weaker.** "You can have 1-2 additional minions active simultaneously" sat at weight 2, the rarer tier, beside "Add 2-4 to your maximum minion count" at weight 4. A player finding the rarer one got half as much. They said the same thing in different words, so they were merged into one, "Add 2-4 to your maximum minion count" at weight 2, on 2026-08-14 rather than re-priced. Issue #339. That one became "Your minions reserve 15%-30% reduced Fervour" when issue #2787 removed the count caps, keeping its weight and its tags.

  

**Deployables and traps have enchantments of their own on the reserve.** "Your deployables reserve 15%-30% reduced Fervour" reaches only what is deployed, and "Your traps reserve 5%-25% reduced Fervour" only traps; the minion enchantment reaches every kind. They replaced "Add +1-3 to your max deployable count" and "Your trap skills get +1-6 to max trap count". The percentages that reach one kind add into one figure, which is why each sentence says "reduced" or "increased" and not "less" or "more". The three War deployables keep the caps their skills state until the War classes are built (issue #1934).

  

**This reverses the rule this document used to state**, which was that a minion's attack deals 30% of its summoner's weapon damage, that it attacks once per second, and that it has no stats of its own. That rule was justified "for two skills". There are fourteen (nine of them the Death skills of issue #2885), and two of them already state their own health and attack rate: a bolt turret has 200 health and fires every 1.6 seconds, a ballista has 500 health and fires every 2.1 seconds. A class whose survival depends on its minions — the Ritualist "survives at range and behind what it summons" — had no way to make them tougher, because minion durability was not stated anywhere.

  

**Scaling from an attribute rather than from weapon damage is what makes minion affixes safe.** Under the old rule, weapon damage affixes already scaled minions, so adding minion damage affixes on top would have scaled them twice from one investment. Once minion damage no longer reads the summoner's weapon, that double count cannot happen. The second protection is structural: no ordinary affix in this game is a multiplier, so an attribute's contribution and an affix's contribution add rather than multiply.

  

**Two numbers are not settled and are tracked rather than guessed here.** The four minion affixes and their values (#337). Whether the three deployable skills state their numbers in data rather than in prose (#338).

  

**Two more were on that list and are now answered rather than dropped.** Which attribute a minion scales from was the fourth, answered above: Spirit for summoned creatures, Agility for deployed machines, 1.0% increased minion damage per point, reaching a minion through a tag rather than through a column. The per-type base health and damage were the third, and are now set in `game/Data/MinionTypes.csv`, the generated table of minion stat blocks. The Imp and the Mote are the two the vertical slice needs; the three War deployables follow when Crossbow and Spear do.

  

### **How scaling reaches a minion: by tag**

**A minion carries tags, and scaling is looked up against them.** `game/Data/MinionTypes.csv` gives each type a `Tags` column — every minion carries `Type.Minion`, exactly one of `Minion.Creature` or `Minion.Machine`, and whatever narrower tags describe how it fights, such as `Minion.Melee` or `Minion.Spell`. A separate generated table, `game/Data/MinionScaling.csv`, holds one row per attribute, required tag and minion stat, with a percent per point.

  

| Attribute | Requires tag | Stat | Percent per point |
| :-- | :-- | :-- | :-: |
| Spirit | `Minion.Creature` | damage | 1.0 |
| Agility | `Minion.Machine` | damage | 1.0 |

  

**A tag rather than a column on the minion, because a column can only ever say one thing.** The first version of this table wrote the attribute directly onto the minion, which could express "Spirit raises this creature's damage" and nothing else. A tag lets a minion answer to more than one attribute, to more than one stat, and to a narrower group than its family — a future affix granting increased minion melee damage reaches an imp and not a mote, with no new machinery.

  

**It is also what stops one attribute raising the wrong minion.** Everything reading `game/Data/Attributes.csv` sums every attribute that names a stat, so a single shared "increased minion damage" entry would let a summoner's Agility raise a summoned creature. Scoping by tag is what makes "declared by the minion type" real rather than a convention.

  

**This is the shape the tag-scoped increase rule already describes**: an increase is a stat, an amount, and the tags it applies to. Minion scaling is that rule pointed at minions, which is why the minion affixes in #337 need nothing new. It is also close to how Last Epoch does it, where only stats explicitly tagged for minions reach them and the tags are layered rather than a single flag.

  

**Only damage is filled in.** Health is expressible in the same table and no figure has been chosen for it.

  

**The Shape column is deliberately separate from the Tags column.** The tags already have a job: an increase from gear applies to a skill only if the skill carries the tags that increase requires. Deciding behaviour from them as well would mean adding a tag to make a skill work silently changed which gear applied to it. Path of Exile draws the same line, keeping the internal type list that gates support gems separate from the identifier that names a skill's code.

  

# **VI. Itemization**

## **Item Slots**

  - Armor: Head, Chest, Shoulders, Gloves, Pants, Boots, Belt
  - Jewelry: 8 Rings, Necklace, Relic
  - Consumables: 4 Potion slots
  - Weapons: See weapon types above

**A ring put on while all eight ring slots are full replaces the worn ring of its own rarity, and hovering a ring compares it with that ring.** The owner, 2026-11-24: "when a ring drops on the ground and actually shows through the filter, it's supposed to compare against whatever ring is of equal tier." With several rings of that rarity worn, the one with the lowest Power Score is replaced, and among equals the lowest ring slot; with none of its rarity worn, the ring of the lowest rarity worn, which is the ring the loot filter judges rings by. A free ring slot is always filled first. Weapons follow the same rule when both hands hold weapons the new one may stand beside: the hand of its own rarity, else the lower hand. A hovered piece, in the bag or on the ground, is always compared with exactly what wearing it would take off.

**The four potion slots each hold a health potion on the keys 2 to 5.** A drink heals 35% of maximum health over 3 seconds, and one potion heal runs at a time. Each slot holds up to 30 charges and a drink spends 10. Every kill adds charges to all four slots by the creature's rarity: Common 1, Elite 3.5, Legendary 6, and 11 for a Herald, a Boss or a Cataclysm Boss. A creature whose death pays no loot or experience adds none. Every slot is full on entering a dungeon and is not refilled on the stairs. A potion heal obeys every rule on healing, Point of No Return's ceiling included. The slots are identical until gems fill their sockets. These are play-test values chosen on 2026-09-25; `docs/DECISIONS.md` has the sources.

  

## **Weapon Sub-Types**

Weapons have a physical sub-type that determines baseline combat properties:

| Sub-Type | Property |
| :-: | :-: |
| Piercing | Ignores 20% of enemy armor |
| Slashing | 10% more damage vs. HP |
| Blunt | 10% chance to stun for 0.75 seconds |
| Magic | 10% more damage vs. shields |

  

**A hit's sub-type is the one every weapon actually swung agrees on.** Two Slashing weapons give a slashing hit. An Axe with a Wand gives no sub-type at all, because a single swing cannot be both Slashing and Magic — this game blends two weapons into one swing, summing their base damage and averaging their attack speed, so there is no first weapon for the swing to belong to. **There is no primary hand**, and the pair stays unordered as it has been since 2026-08-15.

  

**Losing the sub-type is what mixing costs.** Carrying two damage types at once is the primary route to multiclassing, as Dual Wielding sets out. If a mixed pair kept both sub-type bonuses, mixing would be strictly better and matching would be pointless; costing it the sub-type makes the two a real choice.

  

**A shield does not decide anything.** Its own sub-type is Blunt and it is never swung, so it does not count towards the agreement. A sword and board character keeps their slashing hit.

  

**Piercing's 20% adds to the character's own Armor Penetration rather than replacing it.** A character with 80% from gear holding a piercing weapon ignores all of a target's armor.

  

**Blunt stuns rather than doing bonus damage against armor.** Its original property put it in direct competition with Piercing, which already beats armor and has a whole family of affixes that scale it — ignoring armor appears on skills, on critical strikes, on traps and on first hits. Nothing anywhere scales damage against armored targets, so Blunt was a flat bonus with nowhere to grow.

  

The stun uses the shortest duration any designed skill uses. A weapon sub-type that can stun on every hit must not outclass the skills whose entire purpose is stunning, which run to 3 seconds. Crowd control resistance shortens the stun proportionally rather than making it land less often, so a character at 50% is stunned as often and for half as long, and one at 100% cannot be stunned at all. It shortens what is left after the 3 second cap, not before it. An evaded hit never stuns, because nothing made contact; a blocked hit still can, because a block reduces damage rather than preventing contact — provided what got through still clears the damage threshold below.

  

### **Stun and the Anti-Stun-Lock Rule**

**Being stunned repeatedly with no chance to act is the failure this rule exists to prevent.** Many games in the genre let the smallest hit stun, and a player can then be held still until they die. Three rules together stop it, and all three are needed.

  

| Rule | What it stops |
| :-- | :-- |
| A hit must take at least 10% of the target's maximum health to stun | Constant interruption by small hits |
| A target that is stunned cannot be stunned again for 5 seconds | Being chain-stunned by large hits |
| A boss cannot be stunned at all | The player holding a boss still for the whole fight |

  

**A damage threshold alone is not enough**, because large hits could still chain. **An immunity window alone is not enough**, because small hits could still interrupt constantly. The two are a pair.

  

**The threshold is measured against damage actually dealt, not the damage swung.** A hit that armor and resistance reduced to a scratch is a scratch. This is what makes defensive investment stop the interruption rather than only reduce the damage.

  

**A skill whose stated effect is to stun ignores the damage threshold.** Shield Bash, Shockwave Leap, Lunge, Whip Swing, Hammer of Dawn and Heaven's Verdict all state that they stun, and a threshold that made them fail against a healthy target would leave them doing nothing they were written to do. Such a skill does **not** ignore boss immunity, and it does not ignore the immunity window.

  

**Where 10% comes from.** It is the middle of what the genre ships, and the three games surveyed do not agree with each other.

  

| Game | Threshold to be able to stun |
| :-- | :-- |
| Last Epoch | More than 5% of the target's maximum health |
| Path of Exile | About 10% of effective maximum life, because a computed stun chance at or below 20% is discarded |
| Path of Exile 2 | 15%, below which the chance is zero |

  

Taking the middle rather than the strictest is deliberate. This design also has a 5 second immunity window, which is longer than Last Epoch's 1 second and longer than the 4 seconds Path of Exile gives its unique bosses, so the window is doing most of the work and the threshold does not also need to be the harshest of the three.

  

**A boss cannot be stunned at all.** Not resistant, not harder to stun — immune. This is the half of the rule that had to be decided alongside the other two: whatever stops the player being stun-locked is what stops the player chain-stunning a boss, and a boss that can be held still is not a fight.

  

**Why immunity rather than resistance.** None of the three surveyed games uses plain immunity: Path of Exile makes a unique boss immune only while stunned and for 4 seconds after, Last Epoch counts a boss as having 50% more health for the stun calculation, and Diablo IV routes crowd control into a separate stagger meter that must be filled before any of it applies. Outright immunity is the simplest of the four and it is what was chosen.

  

**What this rule covers: hard stops, and nothing else.** An effect is covered when it completely stops the target operating any part of its character. Everything short of that is manageable by the player it is used on, and is limited by its own numbers rather than by this rule.

  

| Effect | Covered | Because |
| ----- | ----- | ----- |
| Stun | **Yes** | The target cannot act at all |
| Knockdown | **Yes** | The target cannot act at all; it is simply on the floor while it happens |
| Slow, such as Cripple | No | Slower is still able to act |
| Damage reduction, such as Weaken | No | Weaker is still able to act |
| Displacement, such as a 4 metre knockback | No | The target can act on arrival |
| Stagger | No | A staggered target can still act. It is a state other effects read rather than a hold |
| Disarm | No | Movement and any skill that does not need the weapon still work |
| Pin, such as Impale, Nail Down, Skewer and Thicket | No | The Disarm sentence with its halves swapped: a pinned target still turns, attacks and uses any skill that does not need movement. Ruled 2026-09-14, issue #1149: no damage threshold, no immunity window, no boss immunity, so pins can be chained and a boss can be pinned |
| Silence | No | A silenced target still moves and uses its basic attack, and an ability it had already begun goes on. It only begins no other. Ruled 2026-10-17: no damage threshold, no immunity window, no boss immunity, so a boss is silenced for the whole time. Crowd control resistance shortens it. A second silence never shortens the one that runs |
| Madness | **Partly** | The target operates every part of itself, but not for the side that owns it. It gets the immunity window and boss immunity, and not the damage threshold. See below |
| Fear | **Partly** | The target moves, but only away from what frightened it, and cannot attack or use a skill. It is treated as Madness is: the immunity window and boss immunity, and not the damage threshold. See below |

  

**Madness takes two of the three rules and not the third.** It is the one effect
that does not sit cleanly on either side of "completely stops the target
operating any part of its character": a maddened target moves and attacks at full
capability, but not for the side that owns it.

  

| Rule | Applies to Madness | Because |
| :-- | :-- | :-- |
| The 10% damage threshold | **No** | The threshold exists to stop small hits interrupting constantly. Madness is not an interruption; it is a redirection, and it does not matter how hard the hit that caused it landed |
| The 5 second immunity window | **Yes** | Shared with stun and knockdown rather than counted separately, so the three cannot be alternated to hold a target continuously |
| A boss cannot be affected | **Yes** | The reason boss immunity exists applies word for word. A maddened boss is not fighting the player, and a boss that can be held out of its own fight is not a fight |

  

**The boss half is the one that had to change.** Madness is 3 seconds, the
longest hold in the game, and it is the only one that is freely rollable: the
suffix "Of Madness" gives a 15% chance on a necklace, relic, ring or weapon, and
the Staff support skill Subjugate applies it directly for 6 seconds against a
burning target. Without boss immunity, a build stacking that affix could hold a
boss out of its own fight indefinitely, reaching by a different word exactly the
outcome this whole section exists to prevent.

  

**Subjugate therefore does nothing to a boss, and that is accepted.** It still
works on everything else, which is where the Staff support slot will spend most
of its uses.

  

**A character with the Avatar of Madness' Broken Mind gives a Boss stacks instead.** Each time that character would madden
a Boss, the Boss gains one stack, at most one a second. At 5 stacks they are used up, and the Boss's next attack also
strikes the Boss itself for three times that attack's damage, whether or not it hits anybody, but for at most 5% of its
maximum health. It still attacks the player: nothing holds it out of its own fight. The number of stacks stands above its
health bar. With Laughing Last an enemy that is no Boss gains stacks too while it refuses a madness, 3 stacks are enough for
all of them, and only a Boss has the limit of 5%.

  

**"The strongest enemy" is the one of the highest rarity, then the one with the most health now, then the nearest.** The Avatar
of Madness' Voices, First Glance and Steady Voice each madden it without a roll. With Broken Mind or Laughing Last that is a
Boss, when one is among them and can gain a stack.

  

**"You madden an enemy" and "a blow between enemies" each mean one thing.** You madden an enemy when a madness starts on it
by your doing or your minions', whichever skill, item or passive laid it. A blow between enemies is a hit of one enemy on
another while one of the two is mad because of you, and also a hit of an enemy on itself. A tick of damage over time is none.
What an enemy loses to such a blow counts as experience for the skill whose hit caused the madness. An enemy that dies from
one is your kill only with Whose Kill, and it is then a kill without a skill: no melee, ranged or spell kill.

  

**Five things decide whom an enemy attacks when madness is about, in this order.** With the Avatar of Madness' Turned Inward a
mad enemy strikes itself and nobody else. Else each of the two enemies of Folie à Deux attacks the other. Else it attacks whoever
taunts it. Else a mad enemy attacks whom Point the Finger names,
and an enemy that is not mad attacks the mad one Mob Rule draws it to. Else it attacks the nearest. With Not You a mad enemy never
chooses the character, not even one that taunts it, and it stands still when nobody else is near. With One of Them the same holds
for an enemy that is not mad, while a mad one is within 10 metres of the character and the character has not hit it for 4 seconds;
a Boss still attacks. An attack already begun still lands where it was aimed.

**In that tree the character has "hit" an enemy when a blow or a projectile of a skill or of the basic attack struck it.** A tick of
damage over time, a pulse of an aura and a blow returned for a blow taken are no hits; with Reciprocity a returned blow is one.

**No madness that picks one enemy goes through a wall.** Delirium, Contagious, The Voices, Folie à Deux and the starting node's hit
that kills each pass over an enemy behind one. Nobody Spared reaches every enemy within its 4 metres, walls or not.

  

**A madness lasts 3 seconds, or the seconds a skill states, and nothing makes it longer:** not a chance above 100%, and no
"increased duration". Only a choice of the Avatar of Madness' tree that says so does: Folie à Deux for two enemies, and Falling
Further In, which keeps every enemy within 10 metres mad until the character's Fervour is empty. The project owner, 2026-12-22. **The
Reaper cannot be maddened**: it attacks the player and nobody else, so a madness would change nothing about it.

  

**Fear moves the target away from what frightened it, and nothing else.** A feared character walks away from the point the fear came from and cannot attack or use a skill; where it cannot go further it stands still. A boss cannot be feared. Fear shares the 5 second immunity window with stun, knockdown and madness, so the four cannot be alternated to hold a target, and like madness it does not need the 10% damage threshold, because it redirects the target rather than interrupting it. Crowd control resistance shortens it as it shortens a stun: a character at 50% is feared for half as long, and one at 100% cannot be feared at all. A creature held by Nowhere to Run cannot move away from its holder, so a feared one it holds stands still. Ruled on 2026-09-25; `docs/DECISIONS.md` has the sources. The Void Wand's Dread Whisper frightens for 3 seconds and is ready again after 3, so used twice in a row it strikes the same enemy twice and frightens it once. **With the Avatar of Madness' Fight, Not Flight a hit on a feared enemy turns the fear into a madness for the time the fear had left**; the 5 seconds go on as they began. With its Run each madness the character would cause is a fear instead.

  

**An immunity to crowd control stops every kind of it:** a stun, a knockdown, a stagger, a knockback, a push, a pull, a launch, a pin, a fear, a taunt, a silence and Madness. Madness since 2026-12-21, by the owner's answer to "Does immunity to crowd control also stop Madness?", so that no sentence needs an exception. **A Crowd Control Resistance of 100% or more is an immunity too**, to all of these but a stagger, which resistance does not shorten. Below 100% it shortens each of them but a stagger and Madness. Cripple, Wither and Weaken are not crowd control, and an immunity to it does not stop them landing.

  

**What an immunity stops can be answered, however often it comes.** The Ravager's Nothing Moves You stuns the enemy whose crowd control was stopped for 1 second, and the Bulwark's Immovable Object strikes it for 3% of maximum health. A stun, a knockdown and a fear ask the target's immunity before they ask its 5 second window, so one that arrives inside that window is answered as well. The stun that answers obeys all three parts of the rule itself: it never holds a boss, and it cannot hold an enemy again within 5 seconds.

  

**A slow is not a stun and is not covered by this rule.** Cripple reduces an enemy's movement and attack speed and leaves it able to act, which is why its reduction caps below total — a full stop would be a stun by another name. The same reasoning applies to Weaken.

  

**Knocking a target back and knocking a target down are two different effects, and only one of them is covered.** Many weapon skills push or floor an enemy, and they do not all do the same thing.

  

| Effect | What a skill says | Covered by this rule |
| ----- | ----- | ----- |
| Displacement | "knocks them back 4 meters", "knocking them aside" | **No** |
| Knockdown | "knocked down for 2 seconds" | **Yes, in full** |

  

**A knockdown is a hard stop, so it carries all three parts of the rule.** It stops the target acting for a stated number of seconds, which is the whole of what a stun does; the target simply happens to be on the floor. Six Ultimates knock down for longer than every stun any skill grants, which run 0.75 to 1.5 seconds: Warlord's Decree, The Gathering, Collapse, No Way Out and Fallen Moon for 2 seconds and Worldbreaker for 3. Leaving knockdown outside the rule would mean the longest hold in the game is the one nothing limits, and that it works on a boss while Shield Bash's 1.5 seconds does not. Shorter knockdowns exist as well, among them the Death Whip's Last Toll for 1.5 seconds and the Death Greataxe's Open Grave for 1 (issue #2885, 2026-11-24), and the rule covers them as it covers a stun of the same length: a knockdown is a hard stop whatever its length. The same exemption applies as for stun: a skill whose stated effect is to knock down ignores the damage threshold, and does **not** ignore boss immunity or the immunity window. The two share one window rather than one each, because two 3-second holds taken in turn is exactly the failure the window exists to stop.

  

**A landed displacement also leaves the target Staggered for 1 second.** The project owner answered on 2026-09-11: "A knockback, pull or knockdown also leaves the target Staggered for 1 second." Asked whether a staggered target can still act, the owner answered yes. So a stagger is not a hold, it takes none of the three rules above, and it needs none of its own. It is a state that other effects read: eleven enchantments apply it, lengthen it, check for it or restrict it, and none of them is written yet.

  

**The three verbs are the ones the owner named.** A knockback and a pull leave the state only when the displacement actually lands, so a shove an immunity refused, or one that crowd control resistance stopped entirely, leaves nothing. A drag is a pull applied after the caster has moved, so it leaves the state too. A knockdown leaves it as well, inside the seconds it already holds the target. **A launch does not**, because the owner named three verbs and a launch is not one of them; `docs/DECISIONS.md` records that as a judgement and what it would take to change it. The tag is `State.Staggered` and `UCataclysmSkillEffects::ApplyStagger` is what applies it.

  

**Displacement is not covered, because it does not hold the target still.** Being pushed four meters costs the target the distance and nothing else; it can act on arrival. There is no damage threshold on it, so a weak hit can still shove, and a boss can be pushed, all but the Void Nexus.

  

**It is limited instead by diminishing distance.** Each displacement applied to a target that has already been displaced within the last 5 seconds moves it **half as far as the one before** — the full distance, then half, then a quarter, and so on. The count resets once 5 seconds pass in which that target is not displaced at all. There is no damage threshold, no immunity flag and no boss exemption: a boss is pushed under the same halving as anything else, because a boss pushed four meters is still fighting, while a boss held still is not a fight. That is the whole difference between this rule and the one above it. **One boss is not pushed: the Void Nexus**, which stands in the middle of its room for the whole of its fight (2026-12-21). A shove on it still lands and staggers it, and moves it nowhere. It has hit no wall, so a skill that hurts a target for being knocked into one, such as Haymaker, does not. **Nor does anything move what a floor's or an enemy's modifier or a boss sets down**, such as an altar, a portal or a bone pyre (2026-12-23): no push, pull, drag, knockdown or exchange of places, and it does not count as a moved enemy. The only exceptions are things whose own words say that they walk or are carried.

**The wagon of Supply Lines moves only by its own walk** (2026-12-23). It rolls to the way out while the player is within 12 meters of it, and no push, pull, drag, knockdown or exchange of places moves it, from the player or from an enemy. It does not count as a moved enemy.

  

**It keeps its damage from floor to floor** (2026-12-30): it comes to the next floor as hurt as it left the last one. The elite of Blood Bond never goes for it. It is never in a Horde dungeon or in the arena of a last boss. The project owner, 2026-12-27: "Supply wagon shouldn't heal inbetween floors, and the Blood Bonded elite shouldn't target it".

  

**It does not always take the shortest way** (2026-12-24). On each floor up to three ways to the stairs are found: the shortest, the longest and one between them. The wagon takes one of them, each with the same chance, and the same floor always gives the same one. The longest is at most twice as long as the shortest. Two ways are different when at least a quarter of the longer one lies more than 12 meters from the other; a floor with only two different ways, or with one, chooses between those. The panel names the way and its length, and the floor map draws what is left of it.

  

**A steady pull is not a displacement in this sense, and is not halved.** Ground that draws enemies in moves them a little every moment for as long as they stand in it, so there is no single shove to count: the Void Staff's Gravity Well draws at 1.2 metres a second and the Void Spear's Axis at 3, from the first second to the last, bosses too, all but the Void Nexus, which nothing moves, exactly as the wells of a Void dungeon draw the player. It also spends none of the rule, so a shove landed inside a well goes its full distance. The project owner, 2026-12-21, asked whether the well should ignore the halving: "your rec", which was yes. Immunity to displacement still stops it and crowd control resistance still slows it. The same holds for every steady pull on the player: the wells of a Void dungeon, the Harvest and the Reaping of the Death boss, the pull and the drag of the Void Nexus, a chasm of Those in the Dark, and the chains of a Nailer. A steady pull moves the body and does not turn it: a player who attacks inside one goes on facing their aim (2026-12-30; a single push, pull or throw still ends that). The project owner, 2026-12-22, asked whether an immunity to crowd control stops the bosses' steady pulls: "Immunity stops them".

  

**The pulls that five nodes of the Singularity's tree add are the second exception.** The starting node, Mutual Attraction, Collapsing Star, Infall and Black Star each pull at their full distance however often the enemy was moved before, and they do not shorten the next pull or push. Walls, other enemies and crowd control resistance can still shorten them. The project owner approved it with the tree on 2026-12-21, and the starting node's pull, 1 metre for each enemy the basic attack hits, at most once every 2 seconds for each enemy, on 2026-12-22: "Yes, pull". The reason is how often they come: under the halving, a pull every 2 seconds moves an enemy less than twice its distance in all, however long the fight lasts, and after five of them a skill's own pull of 3 metres would go 9 centimetres. No other pull of a passive tree is outside the rule: the Ravager's Overreach is halved.

  

**"Move an enemy" is one thing with one count.** The Singularity's tree pays for it, and the words mean the same on every node: a pull, a push or a knockdown, a steady pull included. Each enemy counts at most once a second, however many pulls, pushes and knockdowns reach it. It counts when a wall stops the enemy at once, when the enemy already stands where the pull goes, and when the blow that moves the enemy also kills it, because its body is moved all the same. A chain that drags two enemies back together counts for each enemy it drags. An enemy that refuses the movement does not count: one that is immune to displacement, one whose crowd control resistance leaves no distance, the Void Nexus for a pull or a push, and any enemy for a knockdown that a Boss's immunity, the damage threshold or the 5 second window refused. A launch is not one of the three and does not count, for the reason it does not stagger. Changing places with an enemy (Trade Places) and taking one along (Dragged Under) do not count either. Nor does the enemy the others are drawn to: a skill that pulls a pack toward one of its own members moves each of the others and not that one.

  

**The 5 seconds is the same 5 seconds.** It is the stun immunity window, reused rather than a second number to remember. The two do not interact otherwise — being displaced does not delay a stun and being stunned does not reset the displacement count.

  

**Why distance rather than immunity.** Path of Exile 2 already treats distance as the quantity rather than as a yes or no: skills carry increased knockback distance, and defensive modifiers reduce the distance an incoming knockback moves you. Diablo IV takes the other route, adding a flat 40% to a hidden crowd control resistance per knockback and making the target immune once that resistance reaches 65%. Immunity works there because knockback in Diablo IV comes from skills that can be repeated quickly. **Here it mostly cannot**: all thirteen displacing skills, the skills whose words knock a target back, sit in the Heavy or Movement slot, so the case Diablo IV's threshold exists to stop is bounded by which slots the effect lives in. A Heavy attack is the slow one by design — every Heavy strike and projectile that is not a trap takes 1.2 to 2.2 swings to use, about 0.8 to 1.7 seconds at a weapon's base attack speed (no cooldown since 2026-12-16) — and a Movement skill goes on cooldown. The exceptions are pulses that repeat on a timer: Coil of Embers and Aegis of Dawn push, and Undertow, the aura of the Void's Corrupted Stalker, pulls. Some pulls can land often as well: Death Grip and the Void Warhammer's Weight pull on every blow their user lands, the Void Fist's Beckon is a Heavy with no cooldown that drags the enemy it strikes, the Specials Gallows Chain, Dark Star and Snare Line pull whatever they catch, and the Void Spear's Anchor, ready again after 0.9 seconds, drags the enemies around the one it catches. The Void Whip pulls oftenest: its Ultimate Many Arms nine times in 4 seconds, its Heavy Crack Together with no cooldown, its Special Snatch again after 1.4 seconds. The halving above is what holds all of these, since a target pushed or pulled every second moves less than twice the stated distance however long it stays; that is why Undertow pulses every 6 seconds rather than every second, and why Aegis of Dawn's sentence states the halving (issue #2580).

  

Halving is also the only option under which no skill ever visibly does nothing. Bull Rush and Cinder Rush charge through a crowd "knocking them aside"; under an immunity flag the player would run through enemies that do not react, which reads as a defect rather than as a rule. A halved shove still looks like a shove.

  

**It cannot produce the failure it was written for.** Three displacements inside 5 seconds move a target 4 meters, then 2, then 1 — seven meters in total, and nothing worth measuring after that. A target cannot be held at the far end of a room.

  

**Outright immunity to displacement still exists, as a skill effect rather than as a rule.** Living Pyre, Unstoppable Force and Forge Stance each state that their user cannot be knocked back, and Bull Rush and Cinder Rush grant immunity to all crowd control while charging. Those are unchanged. **Unbroken's holds only while its holder stands** (2026-12-23): walking, they can be staggered and knocked back, and standing again they cannot.

  

### **Enemies displace the player, and the rule above applies with the player as the target**

  

**This was settled on 2026-08-15 and the five immunity clauses above stay exactly as written.** Nothing in the game can currently knock the player back — no enemy modifier, archetype or status effect displaces — so those five clauses are written against a threat the data does not yet contain. That is the intended state rather than an oversight: enemy displacement is coming, and those skills are already balanced for it, so adding it later needs none of them re-tuned.

  

**Three designed enemy abilities are the ones that do it**, and each is chosen because the player already has a skill that does the same thing to enemies:

  

| Enemy | Ability | Why it displaces |
| :-- | :-- | :-- |
| The Brute | Stomp | A 360 degree slam that already stuns for 1.5 seconds. A slam that shoves outward is what Molten Crush and Searing Hook already do, and the Brute is the enemy the anti-stun-lock rule was written for |
| The Hellhound | Hellrush | A charge. Bull Rush and Cinder Rush charge through a crowd "knocking them aside"; a charge that runs through the player does the same to them |
| The Abyssal Warden | Stampede | A charge, for the same reason |

  

**The distance uses the same `Knockback` parameter the player's skills use**, in metres, so displacement is one quantity in the data rather than two. The player's two numeric knockbacks are 4 metres on Searing Hook and 3 on Molten Crush, and Path of Exile's default knockback distance is 4 units, so an enemy shove belongs in the same band.

  

**Every part of the diminishing-distance rule above applies unchanged with the player as the target.** A second shove inside 5 seconds moves the player half as far, there is no damage threshold and no immunity flag, and the 5 seconds is the same window the stun rule uses. That symmetry is why the rule was written for "a target" rather than "an enemy" in the first place.

  

**The three distances, set on 2026-08-16.** Each ability's own table further down states the same figure, and one rule decides all three: an ability that also stuns takes the low end of the band, and one that does not takes the high end. Being moved and being unable to act at the same time is the harshest thing in the slice, so the ability that does both does the smaller of the two.

  

| Enemy | Ability | Shove | Does it also stun |
| :-- | :-- | :-: | :-- |
| The Brute | Stomp | 3 metres | Yes, 1.5 seconds |
| The Hellhound | Hellrush | 4 metres | No |
| The Abyssal Warden | Stampede | 4 metres | No |

  

**A shove is not announced separately in the telegraph.** All three abilities already draw a ground marker and already commit for a wind-up the player can walk out of, so the marker already says "leave this area". A second symbol for the displacement would add a thing to read without adding a thing to do: the answer to being shoved is the same as the answer to being hit, which is not to be standing there.

  

**A shove is always directly away from whatever landed it.** There is no separate rule for a charge, and measuring one showed there does not need to be. A charge meets somebody at the leading edge of its lane rather than beside them — the Abyssal Warden's lane is 1.5 metres to either side, so it makes contact about 1.3 metres short of a target standing 0.75 metres off the centre line — so the shove is diagonal, carrying them forward as well as out. They still finish outside the lane, which is what knocking a crowd aside has to achieve. Being carried forward by something running at you is also the sensible outcome rather than a defect to correct.

**A charge skill with a `Knockback` knocks its enemies aside, since 2026-12-13.** The paragraph above is about the creatures' own abilities, and still holds for them; a creature that uses one of the player's charge skills, as the Pestilence Stalker uses Retch Rush, knocks the player aside. A Movement skill in Charge mode whose row states a `Knockback` pushes each enemy its blow lands on square to the line it is running, to the side the enemy stands on, or to the left of travel for one standing on the line; by the row's distance, or as far as puts the enemy's body 10 centimetres clear of the charger's beside the line, whichever is further. So the charge keeps going rather than pushing the enemy ahead of it and being held there. The owner asked for this after being pinned in a corner. An enemy that refuses the push (displacement immunity, a crowd-control refusal, a target that cannot be knocked back) or evades the blow stays in the lane and still holds the charge. The rows it reaches today are Inexorable, Headlong Charge, Bull Rush, Shield Charge, Cinder Rush, Retch Rush and Severing Rush.

  

**Where this split comes from.** The genre draws the same line. In Path of Exile a knockback does not interrupt the target's actions at all, which is the difference from a stun. Path of Exile 2 keeps knockback as pure movement and puts the act-prevention in Heavy Stun, which is harder to reapply for a short time afterwards. Diablo IV is the clearest: it ships Knockback and Knock Down as separate effects, where Knock Down pins the target in place, and its own documentation says Knock Down does not count as a Stun. Diablo IV also limits repeated knockback, but by an escalating resistance rather than by a damage threshold, which is where the diminishing distance rule above started.

  

**What offensive crowd control gear exists was settled on 2026-08-16.** Two crowd control effects are available as affixes: Chance to cripple, which slows, and Chance to stun, which is new. **There is no affix that lengthens a stun, and there will not be one.** Shortening one is a different thing and is allowed: crowd control resistance shortens an incoming stun, and gear grants that. Narrowed from "scales a stun's duration" by the project owner on 2026-09-17, when resistance became a lever on duration.

  

**Chance to stun is the only lever, and it covers both of the things a stun has.** Up to 100% it raises how often a stun lands. Past 100% it lengthens the stun instead of being wasted, to a cap of 3 seconds. So one affix raises whichever of the two a build has not yet filled, in that order, and a duration affix would be a second lever on a number that already has one. That is the same argument that gave Cripple, Weaken, Shred and Madness one affix each rather than three.

  

**A duration affix would also have a cliff, which is a poor shape for an affix.** A stunned target is immune for 5 seconds, so duration past that point is worth exactly nothing — the target was not going to be stunned again in that window anyway. A player who rolled past the cliff would have wasted the roll and nothing in the interface would say so.

  

**Path of Exile sells increased stun duration and can, because its window is narrower than this one.** There, only unique bosses become immune while stunned and for 4 seconds after; ordinary monsters have no such window, so there is no cliff to run into. Here the window applies to everything that can be stunned at all. That difference is the whole argument, so it is written down rather than only its conclusion.

**A slow's position is settled and is not among those open questions**, and neither is a knockdown's or a displacement's. All three are stated above: a slow is not a stun and this rule does not cover it, a knockdown is covered in full, and a displacement is not covered but is limited by halving its distance on repeat. This paragraph used to list a slow and a knockback as open as well, which made the document say two things at once about each.

  

## **Item Rarities**

**Rarity is not a property an item carries. It is a label for what the item holds.** Every piece has four affix slots and, in slots of their own, up to four enchantments. An item with no enchantment is named by its affix count: one that drops with three regular affixes is a Superb. From the first enchantment, the enchantment count decides: one enchantment is a Legendary, four a Cataclysmic. The project owner ruled this on 2026-12-09 ("Build 4+4 as is") after a measurement; `docs/DECISIONS.md`, the entry of 2026-12-09 "Items hold 4 affixes plus up to 4 enchantments in slots of their own, built as is after a measurement" (pull request #3231) records it. Until then an item had four slots between affixes and enchantments, and an enchantment took an affix's place.

  

| Rarity | Enchantments | Regular affixes | Notes |
| :-: | :-: | :-: | :-- |
| Everyday | 0 | 1 | Common drops, basic affixes |
| Quality | 0 | 2 | Slightly improved base stats |
| Superb | 0 | 3 | Better affix rolls |
| Masterful | 0 | 4 | Strong affixes, good base |
| Legendary | 1 | 4 | Requires gear level 4+ to be imprinted to; a drop above its tier's reach can arrive below it. |
| Mythical | 2 | 4 | Requires gear level 6+ to be imprinted to; a drop above its tier's reach can arrive below it. |
| Ascendant | 3 | 4 | Requires gear level 8+ to be imprinted to; a drop above its tier's reach can arrive below it. |
| Cataclysmic | 4 | 4 | Requires gear level 10 to be imprinted to; a drop above its tier's reach can arrive below it. |
| Sets | — | — | Legendary and above can be part of a named set with 2/6/10 piece bonuses. |

  

**Rarity never changes the model.** An item's geometry comes from its item base
and from nothing else, so a Cataclysmic sword and an Everyday sword of the same
base are the same mesh. Rarity is shown through colour, frame and drop effect
only.

**That follows from rarity being computed rather than stored.** Rarity is a label
for what an item holds, and adding an affix or imprinting an enchantment at the
crafting bench promotes the piece. A model that tracked rarity would therefore
change shape on the bench, in the player's hands, without the item having become
a different object.

**It also sets the model count.** There are
130 item bases, 70 of them weapons of the 14 weapon types and the rest armour
and jewellery. Rarity-per-model would multiply
that by the eight tiers. The base alone determines it, so the number of gear
models this project has to produce is 130. It was 55 until 2026-12-30, when
every armour and jewellery type got six bases and every weapon type five (Item
Bases and Implicits).

**Until a base has a model of its own, a weapon is held with the model its weapon
type had before**: a Falchion with the Sword's, at the Sword's grip, and a
Cestus, like the Fist, with none. The owner's order of 2026-12-30: "A new weapon
base is held with the model of its type's present base and is thrown when its
type is thrown"; own models come with the gear models later.

**Named sets are not an exception, and 130 is the whole model count.** This
paragraph used to say that a named set was the one thing that bought bespoke
geometry, and that adding a set was a decision to fund ten or more models. That
followed from sets being items. **The project owner ruled on 2026-09-08 that a set
is an enchantment**, so a set piece is an ordinary item carrying a set
enchantment and needs no model of its own. Adding a set costs writing, not art.
The Set Enchantments section states the ruling and `docs/DECISIONS.md` records why.

  

That leaves this project without the exception every game in the genre draws,
which is a consequence of the set ruling rather than a separate decision: the
procedural rarity ladder is colour and effects, and here so is the named tier.

  

**An item is called `<rarity> <base> of <word>`.** Everyday Short Sword of Malice, Mythical Robes of the Night. The rarity is the first word, the base supplies the middle, and the last word comes from the item's own strongest suffix affix -- highest tier first, then highest roll -- so the name tells a player something true about what the item rolled rather than being decoration. Each of the 54 suffix affixes carries one word, in the Name Word column of the Affixes sheet in `docs/All_Things_Cataclysm.xlsx`.

  

**An item with no suffix affix is named without the last two words.** An Everyday piece carries one affix and it may be a prefix, so `Everyday Short Sword` is a whole name. The missing words are themselves a signal that the item is thin. Diablo 2 does the same: a magic item with only a prefix has no "of" part.

  

**A prefix affix contributes nothing to the name**, because the rarity has taken that position. That is the one place this departs from the genre, where the first word usually comes from the prefix affix.

  

**Adding an affix promotes the piece.** An Everyday item with an affix added becomes a Quality item, and a Superb item with a fourth becomes Masterful. That is not a special crafting rule; it follows from rarity being the name for the contents. On a piece that carries an enchantment the enchantment count names the rarity, so an added affix leaves it where it is.

  

**An enchantment adds a slot's worth rather than taking an affix's.** Applying an enchantment to a Masterful piece makes it Legendary, and the piece keeps all four of its affixes. Only a piece holding four affixes takes one, and a piece holding four enchantments takes no more. The trade a player makes is in the enchantment itself: each brings a high-power benefit and a drawback with it. Until 2026-12-09 the piece gave up a regular affix of the player's choosing; the coordinating session ruled the same day that it gives up nothing.

  

**Enchantments arrive either way.** One can roll when the item drops, and a player can also apply one afterwards.

  

**A CATACLYSMIC ITEM HAS FOUR REGULAR AFFIXES AND FOUR ENCHANTMENTS.** So the 72 regular affix slots across a set are reached from Masterful up, by eighteen Masterful pieces or eighteen Cataclysmic ones alike, and every affix value in this document was fitted against that figure. Until 2026-12-09 a Cataclysmic item carried no regular affix and a top build was expected to mix the two.

**A PIECE MADE BEFORE 2026-12-09 KEEPS ITS RARITY.** It holds fewer affixes than its rarity now drops with: a Legendary of three affixes and one enchantment, a Cataclysmic of four enchantments and none. Because the enchantment count names the rarity, it is still what it was, and the forge can add the affixes it lacks. Saves needed no change.

  

**A higher rarity is a better item.** Every rarity from Masterful up carries the same four affixes, and each rung above adds an enchantment beside them, so a step up the ladder adds power and gives none up. This reverses what this section said until 2026-12-09, that a higher rarity was "a different item" weighted away from ordinary stats; `docs/DECISIONS.md`, the entry of 2026-12-09 "Items hold 4 affixes plus up to 4 enchantments in slots of their own, built as is after a measurement" (pull request #3231) records the measurement the owner ruled on. Rarity still never changes the model, for the reason above: it is computed and changes at the bench.

  

**A piece with fewer than 4 regular affixes splits them between prefixes and suffixes.** Two prefixes and two suffixes remain the caps, so one affix is a prefix or a suffix, two are one of each, and three are two of one and one of the other.

  

## **What a Kill Drops**

  

**Items drop from enemies, not from floors.** Each enemy rarity has its own expected number of gear drops per kill and its own contribution to how good those drops are. A floor's total is therefore whatever its enemies happened to be, which is decided by the dungeon generator rather than stated here.

  

| Enemy rarity | Gear drops per kill | Material drops per kill | Magic find it adds |
| :-- | --: | --: | --: |
| Common | 0.107 | 0.053 | 0% |
| Elite | 0.333 | 0.167 | 50% |
| Legendary | 0.667 | 0.333 | 100% |
| Herald | 1.333 | 0.667 | 150% |
| Boss | 3.333 | 1.667 | 300% |
| Cataclysm Boss | 6.0 | 3.0 | 500% |

  

**Every count but a Cataclysm Boss's is four thirds of what it was, since 2027-01-01**, and so are the gem and gold columns and the experience of a kill: dungeons became 5, 10 and 15 floors deep, and a campaign walks fewer floors than it did. What a boss or a dungeon is sure to give did not change. The figures below that are dated before that day were taken at the counts of their own day.

  

**The gear column was halved on 2026-11-24, every enemy rarity alike** (issue #2853). The project owner, choosing "Halve gear drops (Recommended)": a tier 1 floor of about 258 creatures dropped about 123 gear pieces and a short Outpost dungeon about 919, so a fresh character wore a whole tier's best drops after one dungeon and spent the floor picking things up. It now drops about 61 a floor. The column keeps its shape, so a rarer enemy is still rewarding in the same proportion; the material, gem and gold columns did not move. Path of Exile 2, Diablo IV's Season 4 and Last Epoch's 1.0 each cut how many items drop in favour of what each one is worth; none of them states a size, so the half is a judgement. Until then a Common kill dropped 0.16, Path of Exile's figure for a normal monster, which covers every kind of drop and not gear alone.

**The drop count is an expected number, not a chance.** It is drawn from a Poisson distribution with the figure as its mean, so 0.107 means about one Common kill in nine drops an item and now and then one drops two, and 3.333 means a Boss drops three or four on average and occasionally none. A chance could not express a Cataclysm Boss dropping six things.

  

**Loot quantity multiplies it.** The baseline is 100%, so a character with no bonuses gets the numbers above unchanged and one at 400% gets four times as many. That is the same percentage described under Attributes, and it is what the Luck attribute, the Increased Loot Quantity affix and the Explorer branch of the empire tree all feed.

  

**A rarer enemy drops better gear, and it does so by adding magic find to its own drops.** That contribution is added to the player's own magic find, not multiplied by it, and the sum then runs through the ordinary rarity cascade. So a Boss is more likely to drop a Cataclysmic item for the same reason a player wearing magic find gear is, and there is no second mechanic to learn.

  

**Why not simply map each enemy rarity to a gear rarity.** There are six enemy rarities and eight gear rarities, so "this enemy drops its equivalent" has no one-to-one form. Expressing it as magic find needs no such correspondence, and it composes with everything else that raises rarity instead of overriding it.

  

**The magic find column follows the enemy power ladder.** The Power Score weights in section X rise 0, 0.05, 0.1, 0.15, 0.3 and 0.5, jumping at Boss rather than rising evenly, and this column is that shape scaled up. So a harder enemy is more rewarding in proportion to how much harder it is, and there is one curve in the design rather than two.

  

**Every slot is equally likely, then every weapon type, then every base.** A drop rolls one of the eleven slots with the same chance each. A weapon then rolls one of the 14 weapon types with the same chance each. Last it rolls one of the bases of that slot, or of that weapon type, with the same chance each. A Head drop is a Helm, a Hood, a Circlet, a Visage, a Diadem or a Casque with the same chance each; a weapon is a sword one time in fourteen, and a sword is a Sword, a Broadsword, a Falchion, a Flayer or a Rune Sword with the same chance each. The owner approved this order with the 126 bases on 2026-12-30: "the game picks the item slot first, for a weapon then the weapon type, and only then the base. Each step is an even pick, so all 14 weapon types stay equally common." Until then a weapon rolled one of the 14 weapon bases, which was the same thing while each type had one.

  

**Every base drops from difficulty tier 1 on, and the order is the same wherever an item is made without a wish for one**: a kill, a chest and a dungeon's reward, a merchant's stock and a boss's hoard all roll their items through it. A merchant shows four weapons of four different types and picks each one's base evenly within its type; a hoard's upgrade for a weapon slot is of the worn weapon's type, and picks its base the same way. One certain weapon base is 1 gear drop in 770 (11 slots, 14 types, 5 bases), and one certain base of any other slot 1 in 66 (11 slots, 6 bases).

  

**Uniform over slots is not the same as uniform over bases**, and the difference matters. There are 70 weapon bases against six for every other slot, so drawing from all 130 bases would make a weapon more than half of every drop, and drawing from all 70 weapon bases would only keep the weapon types equally common for as long as each has the same number of bases. It is also not the same as uniform over WORN POSITIONS: a character wears eight rings and one of everything else, so one drop in eleven being a Ring means each ring position fills about an eighth as often as the helmet does. That is a consequence of the rule rather than a defect in it. The bases in a slot are alternatives rather than a ladder -- one grants armour, another evasion, another energy shield -- so none of them is the good one to hold out for, and weighting them would say otherwise. What gates the QUALITY of a drop is its rarity and the difficulty tier, not which base it is.

  

**Crafting materials drop on a separate roll**, with their own quantity in the table above. They do not compete with gear for the same drop, which is why the Scavenger node on the empire tree can raise material quantity without lowering the number of items that drop.

  

**A kill drops half as many materials as gear, since 2026-11-24, when the gear column halved and the material column did not; a quarter from 2026-11-22.** Materials dropped at twice the gear rate until 2026-08-23, when a play test found the floor cluttered with them and the rate was halved to the gear rate. On 2026-11-21 the owner played again and found the material drops still "way too high", and the rate was cut to a quarter of that. A quarter still brings more upgrade stones than levelling can use: raising an item to level k takes k days of the run plus a day for each 100 residue it carries, and at a quarter a floor brings 1.6 to 5.9 times the stones one day of upgrading uses, depending on the difficulty tier. So the days, not the stones, limit how fast gear is levelled. If a run turns out not to yield enough to craft with, this is what to look at first. The two figures are stated separately in the table above so either can move on its own.

  

**A material's tier is rolled from its own five-rung ladder, each tier four times rarer than the one below.**

  

| Material tier | Drop weight | Share of material drops |
| :-- | --: | --: |
| Common | 256 | 75.1% |
| Uncommon | 64 | 18.8% |
| Rare | 16 | 4.7% |
| Very Rare | 4 | 1.2% |
| Extremely Rare | 1 | 0.3% |

  

So an Extremely Rare material is one material drop in 341, and since five materials share that tier, a named one such as Purified Essence is one in 1,705. That figure is what the tier weight was chosen against: Purified Essence is the only thing that clears the Consumption Threshold, so it has to be something a player can count on eventually having. Which material within a tier is an equal chance.

  

**Magic find raises a material's tier, which departs from the genre.** Path of Exile's item rarity does not affect its currency at all. It applies here because the enemy rarity contribution exists so that a harder enemy is more rewarding, and materials are half of what a kill gives; without it a Cataclysm Boss would hand over twenty-four pieces of Tier 1 dust.

  

**Magic find multiplies each material tier's weight, the same way it does for gear, and the rarer the tier the more of it the tier receives.** Magic find first passes through the same diminishing returns as gear, `mf * 400 / (mf + 400)`. Common's weight is never multiplied. Extremely Rare's is multiplied by one plus that figure over 100, raised to the material reach of 3, and the three tiers between take an even share of that exponent. Every weight stays above zero, so no tier can be removed at any magic find. The reach is also low enough that no amount of magic find makes a rarer tier commoner than the one below it.

  

| Enemy killed | Magic find it adds | Common | Uncommon | Rare | Very Rare | Extremely Rare |
| :-- | --: | --: | --: | --: | --: | --: |
| Common | 0% | 75.07% | 18.77% | 4.69% | 1.17% | 0.29% |
| Herald | 150% | 57.42% | 24.96% | 10.85% | 4.72% | 2.05% |
| Boss | 300% | 49.16% | 25.99% | 13.74% | 7.26% | 3.84% |
| Cataclysm Boss | 500% | 43.28% | 26.02% | 15.64% | 9.41% | 5.66% |
| any, with unlimited magic find | -- | 27.72% | 23.17% | 19.37% | 16.19% | 13.54% |

  

**Until 2026-11-02 a Cataclysm Boss dropped no Common materials at all, and this section called that the intended shape.** Magic find used to multiply each rung of the cascade and cap it at certainty, so at 500% the Uncommon rung reached certainty and nothing fell through to Common. That was the same fault that made a Boss drop one rarity of gear, and it was removed from materials the same way (issue #891). The rarer the enemy, the better its materials still are: a Cataclysm Boss drops Extremely Rare materials nineteen times as often as a Common enemy does.

  

**A material tier is not capped by the difficulty tier, unlike gear rarity.** The design gates gear rarity, gem rarity, upgrade stones and weapon damage types on the difficulty tier and says nothing about materials. A cap here would be a new gate, and it would sit oddly beside crafting itself having none: what stops a tier 1 player owning a T7 affix is cost. So a shallow dungeon can produce an Extremely Rare material, rarely, and that is a windfall.

  

**A drop on the ground is shown as its name, and clicking the name picks it up.** There is no item model lying on the floor to identify by shape: what the player reads is the item's own name, coloured by its rarity, and what they click is that name. The rarity colours are listed under Interface Colour, which already says they appear on "the marker over a drop on the ground", and the same section requires the marker to differ by shape or motion as well as by colour so that colour is not the only channel.

  

**A character has to be within three metres of a drop to take it, and a click from further off walks them there first.** Clicking a name across the room is a move order that ends in a pick-up rather than a refusal, which is what every game in the genre does. Three metres is Diablo's own pickup radius of three yards, borrowed because no other game in the genre publishes a figure: Path of Exile increased its pickup range in 3.25 without stating either the old value or the new one, and Last Epoch states none. So it is the right order of magnitude taken from a shipped game rather than a measured equivalent, on the same footing as the 0.16 drops a Common enemy gives, and it is expected to move once it has been played.

  

**Crafting materials within fifteen metres are collected without a click; gear never is.** The three metres is how near a click has to happen from, not a radius that sweeps things up. Crafting materials are the exception, by the project owner's decision of 2026-08-23: a material lying within fifteen metres of the character, five times the click range, comes to them on its own, because a material is an interchangeable quantity and collecting it is not a decision (issues #851 and #883). A piece of gear is never collected automatically, at any distance, because taking one is a decision the player makes after reading it. **Gold is collected the same way as a material**, within the same fifteen metres; the Gold paragraphs below say why.

  

**A piece of gear goes on by itself when a slot it fits is empty, and into the bag when none is.** Asked for by the project owner on 2026-11-28; on 2026-12-21, asked whether rings and other two-of-a-kind slots fill the second one too, the owner answered "Fill both slots". So a ring goes on while any of the eight ring slots is empty. It never replaces something worn. A one-handed weapon goes on when a hand is free and the loadout stays legal; a two-handed weapon only when both hands are empty. A piece that would take Worn Residue to or past the Consumption Threshold is not put on, because putting one on asks the player first: it goes to the bag. A full bag does not stop a piece whose slot is empty (issue #2981).

  

**The reach is measured flat, ignoring height.** A drop lands at the height of the creature that dropped it, so measuring in three dimensions would make loot from a tall creature, or from one that died on a step, quietly harder to pick up than the same loot on level ground, with nothing on screen to explain why.

  

**A floor object is clicked the way a drop is, and it offers a choice rather than an item.** Some dungeon modifiers place things on a floor for the player to act on: a totem to embrace or cleanse, and in time altars, chests and relics. Each shows its name over it as a drop does, and clicking the name within three metres opens a panel of what it offers, with a button for each choice and one to leave; a click from further off walks the character there first, as it does for a drop. The panel does not pause the game, even in a dungeon where a menu screen does (Pausing, under Controls and Key Bindings): it is a choice made in the world, not a menu, so creatures go on while the player decides; Esc closes it as its leave button does. Choosing is final: the modifier that placed the object answers it, and the object usually goes. No new key is needed, because the left mouse button already picks up what is named under the cursor.

  

**Every one of those numbers is an average, and the count varies on every kill.** A Boss's 5 means five items on an average kill, not five items on every kill: the actual number is drawn from a Poisson distribution with the table's figure as its mean, so a Boss usually gives between 1 and 10 and a Common enemy usually gives none. That applies to crafting materials too, on their own separate roll.

  

**A kill can give nothing whatever the enemy was**, including a Cataclysm Boss, because a Poisson draw reaches zero at every mean. The ordinary drop of a Boss can still be nothing; **since 2026-12-02 a placed Boss also drops guaranteed items beside it** (issue #3047, below the Cataclysm Boss's piece), so a hard fight never pays nothing.

  

**These numbers are a starting point and are expected to move.** The 0.16 for a Common enemy is Path of Exile's published figure for a normal monster, taken because this design had none of its own; their figure covers currency and everything else a monster can drop rather than gear alone, so it is the right order of magnitude rather than a measured equivalent. Every number in the table is a column of the Enemy Drops sheet in `docs/All_Things_Cataclysm.xlsx` and changing one is a cell edit.

  

**A kill can drop gold too, as piles lying on the floor.** The project owner ruled on 2026-11-18 that gold comes from creature kills, "larger for rarer creatures and deeper floors, as gear and materials drop today" (issue #2742). How many piles a kill drops is an expected number, drawn as the drops above are, and it is twice the gear column: 0.213 piles for a Common kill and 12 for a Cataclysm Boss. It was the gear column itself when gold was ruled, until that one halved on 2026-11-24 (issue #2853); the gold column did not move, as the drop supply proposal the owner adopted recommended. How much a pile holds depends on where the kill happened and not on what was killed: the difficulty tier being played and the floor. That is Diablo II's shape, in which a rarer monster drops more piles and a pile's value follows the level.

  

| Difficulty tier | Gold per pile on floor 1 | More per floor deeper |
| --: | --: | --: |
| 1 | 10 | 10% |
| 2 | 30 | 10% |
| 3 | 60 | 10% |
| 4 | 100 | 10% |
| 5 | 140 | 10% |
| 6 | 190 | 10% |
| 7 | 240 | 10% |
| 8 | 300 | 10% |

  

**A pile on floor f holds the floor 1 figure plus 10% of it for each floor deeper**, so floor 11 holds twice floor 1 (4% and floor 26 until 2027-01-01, when dungeons became short), and then 0.8 to 1.2 times that at random, as a whole number of gold. So a deeper dungeon pays more gold: depth and reward are the same axis. The tier figures are the tier 1 pile times the middle of each tier's Power Score band over tier 1's, rounded: 1, 3, 6, 10, 14, 19, 24 and 30. Gold therefore grows with the game's own measure of a tier, about thirty times over the eight, which sits between Diablo IV's difficulty bonus to gold (about four times) and Diablo III's (about seventy).

  

**Neither magic find nor loot quantity raises gold.** Diablo II and Diablo III keep gold apart from magic find, and this design has gold modifiers of its own: the empire tree's Economic Zones and Coinage, and the city upgrade that makes the dungeons on a city drop more gold, beside a separate magic find one.

  

**Gold is collected without a click within fifteen metres, as a crafting material is, and its name is drawn at any distance.** Path of Exile 2, Diablo IV and Last Epoch all collect gold by walking near it, and the reason this design sweeps up materials, that collecting an interchangeable quantity is not a decision, holds for gold more strongly still. A pile's name is its amount, "12 gold", drawn in a muted gold with the thinnest border, which keeps it apart from a Legendary item's yellow name and five-pixel border. Taking a pile adds it to the character's balance (see Storage) -- its lethality mode's, held by the account, or a Solo Self-Found character's own -- and not to the bag. The balance is shown on the empire map's status line and on the inventory screen's header line. Piles still lying on a floor when it is left are lost, as every drop is.

  

**A Solo Self-Found character's kills drop gold too, into its own balance.** The project owner ruled so on 2026-11-18 ("ssf characters can earn gold though"). Its gold is its own, as the Storage section says, so it is held in its character record and shared with nothing, where every other character's goes to its lethality mode's balance.

  

**Only a creature's own death drops gold.** What a dungeon rule hands out (Luxury Hoarders, Pandora's Box, the Reality Chamber, Soul Chains) is items and materials only; The Infested Hoard's extra drop is still read as an item or a material; and Famished Beasts eats "dropped items", which gold is not.

  

**Every figure in the gold paragraphs is a judgement**, ruled by the coordinating session under the owner's delegation of unstated numbers, and `docs/DECISIONS.md` records the sources and what each figure rests on. They are the Gold sheet of `docs/All_Things_Cataclysm.xlsx`, one row per difficulty tier, and the Gold Drops column of its Enemy Drops sheet.

  

## **Affixes**

Affixes are the ordinary stats on gear, separate from the enchantments below. Every piece has up to 4 affix slots, so a full set of 18 pieces has 72. A dual wielder carries a nineteenth piece and has 76; see A Two-Handed Weapon Is Worth Double below for why the two come out equal in affix value regardless.

  

### **Affix Tiers**

Every affix has seven tiers, T1 to T7, because the crafting material that raises them (the Potency Crystal) levels an affix to T7. One shared curve produces all seven from the affix's top value. Which of the seven a DROP can roll is set by the difficulty tier; crafting is limited by cost rather than by tier. See What Tier an Affix Can Roll At below.

  

**The curve is linear.** Tier N is worth N/7 of the affix's T7 value. Every step up is worth the same as every other, so the value of one more upgrade never falls off.

  

That is a deliberate pressure point rather than a convenience. The game's central tension is that a day at the forge is a day not defending the empire, so the choice to upgrade gear rather than run a dungeon has to stay uncomfortable for a whole run. A front-loaded curve hands over most of an affix's value in the first few tiers and makes the later ones easy to skip. The cost side already curves, because gear upgrade levels cost 2^N − 1 stones, so diminishing returns arrive through rising cost rather than falling value.

  

### **Every Tier Is a Range**

A tier is not a single number. An affix rolls somewhere in a band reaching **25% below** its tier's top value, and where it lands is the difference between a good item and one worth rerolling.

  

Without ranges, two crafting materials do nothing at all. The Corrupted Mote rerolls an affix value, and the Primal Spark perfects a roll. Perfecting is meaningless if a tier has one value, and rerolling is meaningless if the reroll cannot change it.

  

**Bands overlap between adjacent tiers, and that is intended.** A perfect T6 roll can beat a poor T7 one. With seven tiers there is no way to have both non-overlapping bands and rolls large enough to change a build, because a band worth caring about is necessarily wider than the gap between tiers. A roll that matters is worth more than a clean ordering.

  

**The overlap reaches exactly one tier and never two.** A tier's floor is 0.75 of its own fraction, so tier N is undercut by tier N−1 only when N is above 4, and by tier N−2 only when N is above 8, which cannot happen with seven tiers.

  

### **What Tier an Affix Can Roll At**

Seven tiers do nothing for progression unless something says which of them a drop can reach. Without a gate a tier 1 dungeon drops a T7 affix, and the tier ladder is decoration.



**A drop rolls affixes up to `min(7, difficulty tier + 1)`. Crafting has no difficulty tier gate; it is gated by what the player has learned: an affix is added at tier 1 and raised one tier at a time, never past the tier learned for it by dismantling** (issue #2919, the owner's rulings of 2026-11-25 and 2026-12-16; "Learning Recipes by Dismantling" in section VII). A hybrid affix has no tier 1 or 2, so a drop and a craft both start it at tier 3 ("Hybrid Affixes", below).



**The difficulty tier is the design's own gate, twice already.** Gear and gem rarity reach one rarity above the difficulty tier. The best upgrade stone that can drop is capped by the current difficulty tier. This is the third use of the same shape, not a new mechanism. (A weapon's damage types were a third such gate until 2026-10-25, when the owner removed the tier cap on them.)



| Difficulty tier | Highest affix tier a drop can roll | Highest gear rarity a drop rolls unpenalised | What else that tier brings |
| :-: | :-: | :-: | :-- |
| 1 | T2 | Quality | +3 upgrade level |
| 2 | T3 | Superb | +4 |
| 3 | T4 | Masterful | +5 |
| 4 | T5 | Legendary | +6 |
| 5 | T6 | Mythical | +7 |
| 6 | T7 | Ascendant | +8 |
| 7 | T7 | Cataclysmic | +9 |
| 8 | T7 | Cataclysmic | +10 |

*Upgrade level is the reference progression stated in section IV.*

**The gear rarity column is not a cap. Every gear rarity can drop at every difficulty tier.** It says how far up the ladder a drop rolls at full weight. Above that, a rarity is halved once for each further rung, all the way to Cataclysmic.

**It was a hard cap until the project owner played it.** Nothing above the column could drop at all, which left difficulty tier 1 producing only Everyday and Quality items. Issues #870 and #886. Diablo II has no hard gate on item quality either: a shallow monster can produce a high-level unique at a much reduced chance rather than never.

**A drop's rarity is not capped; its upgrade level follows the tier.** The project owner ruled it on 2026-12-16, chosen option verbatim "Rarity drops, strength by tier (Recommended)": any rarity can drop at any tier, and the upgrade level it arrives at follows the tier, not the rarity. It reverses a hard cap of 2026-11-24 (issue #2853, "Hard cap by tier"), under which nothing rarer than rarity number tier + 3 could drop at all. The owner on why the cap had to go: it "kinda ruins the loot chase and dopamine hits and makes grinding the dungeons boring". So a tier 1 Cataclysmic can drop and carries its four enchantment slots; what it does not bring is the +10 its rarity would otherwise force.

**A rarity above the tier's best is divided again, by 5 a rung.** The owner asked the same day for a tier 1 Legendary in about one dungeon in 8 to 10, and said "I want mythical and above to be extremely rare in t1. It's ok if players almost never see them". The owner chose "Keep tiers 2-4, cut above (Recommended)": every rarity at or below the tier's best keeps the chance it had under the cap, and each rung above it is divided by 5 on top of the halving. With no magic find a tier 1 Legendary is about one gear item in 7,500, about one in 9 Outposts in play, and a tier 1 Cataclysmic about one in 935 million.

**The tier's best rarity** is rarity number tier + 3, stopping at Cataclysmic: the old cap, kept as a figure. A drop arrives at the smaller of its rarity's upgrade gate and the gate of the tier's best rarity:

| Difficulty tier | Tier's best rarity | Legendary arrives at | Mythical arrives at | Ascendant arrives at | Cataclysmic arrives at |
| :-: | :-: | :-: | :-: | :-: | :-: |
| 1 | Masterful | +0 | +0 | +0 | +0 |
| 2 | Legendary | +4 | +4 | +4 | +4 |
| 3 | Mythical | +4 | +6 | +6 | +6 |
| 4 | Ascendant | +4 | +6 | +8 | +8 |
| 5 to 8 | Cataclysmic | +4 | +6 | +8 | +10 |

Everyday, Quality, Superb and Masterful arrive at +0 at every tier, as they always did. Magic find moves a drop's chances and not its arrival level. A gem's rarity is rolled the same way as gear's, so every gem rarity can drop at every tier too; a gem has no upgrade level. Clean Sweep's bonus item, which its node promises at Superb or better, rolls from Superb up at every tier.

**A Cow Level rolls at the next tier's chances, and its drops arrive at the next tier's levels.** Since 2026-12-04 (#3153) a Cow Level rolls gear and gem rarity at the next difficulty tier's chances (the Cow Level row under Dungeon Sub-Types), and the arrival level is read at that same tier: a Legendary from a tier 1 Cow Level arrives at +4, where one from an ordinary tier 1 floor arrives at +0, and an Ascendant from a tier 3 Cow Level at +8 against +6. At tier 8, the last, it rolls at its own tier.

**THE CATACLYSM BOSS ALWAYS DROPS ONE PIECE OF THE NEXT TIER'S BEST, beside its ordinary drops.** Ruled by the project owner on 2026-11-24 (issue #2853): "always drop a single piece of loot that is 3 tiers above the current tier when possible ... show them what they have to look forward to getting in the next tier", and the chosen option "The next tier's best (Recommended)". The Gatekeeper, placed at the Cataclysm Boss rung on the last floor of the Cataclysm boss dungeon once a run, drops exactly one piece of gear of the next tier's best rarity, rarity number tier + 4, stopping at Cataclysmic: one rung above the tier's own best. Its rarity is given, not rolled, so it arrives at its rarity's own upgrade gate: a tier 1 piece is a Legendary at +4, where a rolled tier 1 Legendary arrives at +0. It is one piece whatever the loot quantity.

| Difficulty tier | The Cataclysm Boss's piece |
| :-: | :-: |
| 1 | Legendary |
| 2 | Mythical |
| 3 | Ascendant |
| 4 to 8 | Cataclysmic |

**Ruled 2026-12-02 and 2026-12-04, and built (#3037, slice S6): with the Cataclysm dungeon's floors gone, the boss of its last arena also drops a hoard** of a few items of the tier's best rarity, some of them guaranteed upgrades, and the crafting materials the floors dropped. The next-tier piece above stays beside it, one piece as before. Counts by tier are in "What the bosses drop in place of the floors", under "The Cataclysm dungeon as boss arenas".

**A PLACED BOSS ALWAYS DROPS GUARANTEED ITEMS, beside its ordinary drops, and more the deeper its dungeon.** Ruled by the project owner on 2026-12-02 (issue #3047), verbatim "Yes, as proposed (Rec.)", after "Nobody likes doing a hard fight and getting nothing for it." The Boss at the exit of a dungeon's last floor drops 2 + floor(floors / 10) items, 1 + floor(floors / 20) of them at the tier's best rarity and the rest one rung below it. The Boss at the exit of an Elite floor that is not the last drops 1 item, one rung below the best. Each is exactly its rarity, gear only, and neither loot quantity nor the Power Score gap changes how many. Depth is the reward axis, so a deeper dungeon's last boss pays more:

| Floors in the dungeon | Guaranteed items | Of them at the tier's best |
| :-: | :-: | :-: |
| 5 to 9 | 2 | 1 |
| 10 to 19 | 3 | 1 |
| 20 to 29 | 4 | 2 |
| 30 to 39 | 5 | 2 |
| 40 to 49 | 6 | 3 |
| 50 to 59 | 7 | 3 |
| 60 to 69 | 8 | 4 |

The Cataclysm Boss takes its one piece above and not these as well: a judgement, recorded in `docs/DECISIONS.md` (2026-12-02, #3047). A lair's Cursed Abomination and a Rift's last boss stand at a boss floor's exit and do take them. `loot.guaranteed_boss_drops` is the model's copy.

**A Cataclysm's boss whose death does not win the run takes a last floor's guaranteed items, and no hoard: 2 items, one at the tier's best and one a rung below.** Ruled by the coordinating session on 2026-12-09 (issue #3047): "An earlier per-Cataclysm boss, one that does not win the run, takes the last-floor guaranteed items. The run-winning boss keeps the hoard alone, and does not also take the guaranteed items." Its one arena is counted as the floors walked, 1, and not the dungeon's recorded depth, a judgement of the coordinating session recorded in `docs/DECISIONS.md` (2026-12-09, #3047), to be revisited in play under issue #3239.

**Why the unpenalised reach is one above the tier rather than level with it.** The same reason the affix tier column gives: with it sitting exactly on the tier, the best thing a dungeon produces at full weight is something the player can already make, so the only reason to run one is quantity. The eighth rarity and the eighth tier both being the last means tiers 7 and 8 are unpenalised the whole way up, exactly as affix tiers 6, 7 and 8 all reach T7.

**What a drop *may* be is not what it is *likely* to be.** The likely answer also moves with the difficulty tier: the four ordinary rarities flatten toward Masterful as a player goes deeper, while Legendary and above keep the same share at every tier. A tier 8 player mostly finds Masterful and Superb; a tier 1 player mostly finds Everyday.

**The affix tier column IS still a hard cap.** Only gear rarity changed.



**The drop cap reaches T7 at difficulty tier 6 and stays there.** There are eight difficulty tiers and seven affix tiers, and the one-above rule spends the difference at the top: tiers 6, 7 and 8 all reach T7 on a drop. That is where it costs least, because gear rarity, gear upgrade level and filled sockets are all still rising through those tiers.



**Every tier at or below the cap stays in the pool.** A drop rolls uniformly from T1 up to the cap, so a tier 8 drop averages T4 and reaches T7 about one time in seven. A drop that always handed over the cap would not be a drop, it would be a delivery, and the crafting materials that reroll and perfect a value would have nothing left to do.



**That is what the genre does.** Path of Exile gates modifier tiers on item level: item level expands which tiers are available rather than removing the low ones, so a high item level gives an item better potential and guarantees nothing. Last Epoch gates the same way on area level. It is also the shape this document already uses for damage types on a weapon, one section below.



**Crafting is not gated by the difficulty tier. Learning says how high, and cost is what limits it how fast.** The Potency Crystal raises an affix one tier at a time, at any difficulty tier, up to the tier the player has learned for that affix, and T7 once it is learned. The owner, 2026-12-16: "you can't just go from t1 to t7. You should always have to go from t1 in order all the way up." What stops a tier 1 player owning a set of T7 affixes is first what they have learned, which comes from dismantling pieces that carry the affix, and then what the climb costs: each step is a craft, a craft takes days equal to the tier it reaches, so one affix from nothing to T7 is 1 + 2 + ... + 7 = 28 base days, and a day at the forge is a day not defending the empire. Reaching the top early is possible and expensive, which is a decision rather than a rule.



**No affix tier is drop-only, and the one-above rule is what gives a drop its own reason to exist.** Last Epoch makes its top two tiers uncraftable, and its stated reason is that crafting made near-perfect items too easy to reach, which removed the reason to hunt for gear. This design answers that with the plus one instead: the best affix a dungeon can drop is one tier above what the player has otherwise reached, so a good drop is always something worth having. A dropped high tier also saves the days at the forge that raising it would have cost, and a day at the forge is a day not defending the empire, which is this game's scarcest resource.



### **Resistance Affixes**

Three families, differing in how many resistances one roll covers. Per-type value falls as breadth rises; total coverage rises, which is what stops the narrow family being strictly better.

  

| Family | Covers | T7 value each | Best when |
| :-- | :-: | :-: | :-- |
| Single resistance | 1 | 20% | Few Cataclysms are active |
| Two resistances | 2 | 14% | The middle of a run |
| All resistances | 8 | 6% | Many Cataclysms are active |

  

The efficient family changes as a run goes on, which is the point of having three. A difficulty tier is a run and each tier adds a Cataclysm, so the number of resistances that matter grows from one to eight. A single-resistance affix is the best use of a slot when one Cataclysm is active and nearly worthless when eight are; an all-resistance affix is the reverse.

**The all-resistances family does not roll on a difficulty tier 1 drop; single and two resistances still do.** Decided by the project owner on 2026-11-24 (issue #2853), choosing "No all-resist at tier 1 (Recommended)". At tier 1 a run faces one Cataclysm, so an all-resistances roll is the weakest family in combat and the strongest in the Power Score, which counts all eight types: one roll was 24 to 29 points, and the family was 58 to 65 per cent of a fresh tier 1 character's resistance points. Path of Exile gates its own all-resistances suffix the same way, from item level 12, where its single-resistance suffix starts at 1. Another affix takes the place on the drop. Crafting is not gated, so a tier 1 player can still forge one.

  

Capping all eight resistances at tier 8 costs about 12 affix slots out of 72 with perfect rolls, and about 16 with the worst rolls. That difference of roughly 4 slots of gear is what the perfecting and rerolling materials are worth.

  

### **Health and Damage Affixes**

These have no breadth axis. What they have instead is the two ends of the stat pipeline from section IV: a flat affix enters the base bracket, an increased affix joins the multiplier.

  

| Affix | T7 value | Rolls between |
| :-- | :-: | :-- |
| Flat maximum health | 120 | 90 and 120 |
| Increased maximum health | 12% | 9% and 12% |
| Flat damage | 18 | 13.5 and 18 |
| Increased damage | 125% | 93.8% and 125% |

  

**Neither kind is strictly better, which is the reason for having both.** A flat affix is multiplied by every increase already on the character; an increased affix multiplies every flat point already there. So flat wins early in a build and increased wins later, and every increase already present pushes that crossover further away.

  

**Increased damage is ten times increased health because damage and health are on different scales**, which is ordinary for the genre. That is also what forces flat damage to be small: a character with six increased damage affixes is already multiplying by 8.5, so the bracket those multiply has to stay around 200 at tier 8.

  

### **Damage Against a Target's Type**

Eight affixes, one per damage type: **increased damage against War / Demonic / Death / Pestilence / Famine / Celestial / Chaos / Void enemies**. Each gives **400% at T7**, against the generic Increased Damage affix's 125%.

  

**They read the target, not the weapon.** An enemy has a damage type of its own, which is its Cataclysm's; see section X. This affix applies when that type matches and does nothing otherwise. Because it reads the enemy, how many damage types the player's weapon carries has no effect on it.

  

**They add into the same bracket as Increased Damage.** The pipeline is (base + flat) x (1 + increases) x more1 x more2, and a conditional increase joins the increases bracket rather than becoming a third multiplier. That is what Diablo 4 and Last Epoch both do: a damage bonus with a stated condition is additive.

  

**They are prefixes, in the same slots as Increased Damage**, so a player choosing one gives up the other on that piece. That competition is what makes it a choice.

  

| Affix | T7 value | Best when |
| :-- | :-: | :-- |
| Increased damage | 125% | Many Cataclysms are active |
| Increased damage against one type | 400% | Few Cataclysms are active |

  

**Where 400% comes from.** It is the ratio this game already pays for narrowing a modifier from all eight damage types to one. The resistance families give 20% per type at breadth one and 6% per type at breadth eight, so narrowing is worth about 3.33 times. The generic damage affix is the breadth-eight case, because it applies whatever the target is. 125% times 3.33 is 417%, rounded to 400%.

  

**What that produces across runs.** The number of active Cataclysms is the difficulty tier: it is fixed for the length of a run and grows only between runs, when defeating the boss dungeon adds a Cataclysm to the next one (see Ending a Run). The generic affix is worth 125% whatever stands in front of the player; a type-specific one is worth 400% against its own type and nothing against the other seven, so across C active Cataclysms it averages 400/C. The two are equal at C = 3.2. The type-specific affix is the better use of a prefix at tiers one to three and the generic one from tier four onward. That is the same shape the resistance ladder has, and it is where the reason to change equipment between runs comes from.

  

**There is no two-type or all-type version.** The all-type version is the generic Increased Damage affix, which already exists; a second one would be the same affix twice. A two-type version would sit between them, in the way the two-resistance affix does, and is deliberately not built yet: the two ends have to be played before a middle rung can be priced.

  

### **Scaling Damage Over Time**

Three affixes, one for each of the three numbers a damage over time effect has. Each gives **52% at T7**.

  

| Affix | T7 value | Raises |
| :-- | :-: | :-- |
| Increased damage over time | 52% | How much one tick deals |
| Increased damage over time frequency | 52% | How many ticks happen per second |
| Increased damage over time duration | 52% | How long the effect runs |

  

**All three affixes exist because all three numbers multiply**, which the "Applying Damage Over Time and Other Effects" section states. Two of the three had no affix and no stat at all until this was written, so a character could roll ten different chances to apply an ailment and never make one of those ailments hurt more.

  

**Where 52% comes from.** It is solved, not chosen, and it has to be solved because the three multiply each other. Six affix slots spent on Increased Damage multiply a direct-hit build's damage by 8.5, and six slots is the build the damage numbers in "The Damage Target" are fitted against. Two slots on each of the three damage over time affixes has to reach the same 8.5, so each affix is the value that satisfies (1 + 2v)³ = 8.5. That is v = 52.04%, rounded down to 52%.

  

**Setting any one of them against an existing affix would give the wrong number.** Increased Damage is 125%, but three affixes at 125% each would multiply damage over time by 8.5 × 8.5 × 8.5, not 8.5. This is why the three could not be priced one at a time and why the affix that already existed, Increased Damage over Time Frequency, was wrong at 12%: it had been set to match Increased Armour and Increased Maximum Health, on the assumption that ticking faster only changed when damage arrived rather than how much of it there was.

  

**The comparison holds the slot count fixed and nothing else, and it only holds at six slots.** An additive bracket and a product of three brackets cross exactly once. Below six slots a damage over time build is behind a direct-hit build spending the same, and above six it is ahead — about 1.8 times at twelve slots and about 3 times at eighteen. That shape follows from the three levers multiplying, which is deliberate, but the size of it has not been played and is expected to move.

  

**One set of three stats is shared by every damage over time effect.** Not one set per ailment. Six of the ten ailment affixes apply a damage over time effect and skills apply burn outright as well, so three levers each would be eighteen affixes serving one build archetype, against the eight the whole Damage Against a Target's Type family costs. It also matches the stat that already existed: there has only ever been one Damage over Time Frequency, shared by everything.

  

**The Efficacy attribute keeps granting 1% increased damage over time frequency per point and does not grant the other two.** One attribute point buying three multiplying increases would make Efficacy strictly the best attribute for any damage over time build, and no other attribute compounds that way. The 1% is also already generous once frequency counts as damage: 100 points of Efficacy multiply damage over time output by 2.0, where 100 points of Ferocity — the direct-hit damage attribute — multiply a direct hit by about 1.56 through critical strike chance and multiplier together.

  

### **The Damage Target**

The damage numbers are not chosen. They are read off the enemy statistics in section X and fitted to them.

  

An average Common enemy at difficulty tier 8 has 4,848 health and should take **2 non-critical strikes** to kill. That is not 2,424 damage per hit, because the creature also carries 673 armor, which stops 9.5% of every hit before it reaches health. The damage a player has to deal is **2,679 per hit**. Solving the pipeline backwards, a character spending 6 slots on flat damage and 6 on increased damage needs a base of 315, of which the affixes supply 228. The weapons supply the remaining 87.

**The figures moved on 2026-11-25 with the whole-number affix ranges (issue #2883) and the enemy rebalance that ships with them (issue #2884).** Flat damage tops at 38 a slot where it was 22, so the affixes supply 228 where they supplied 132; and every creature's health at tier 8 is 1.44 times what it was, so the target is 2,679 where it was 1,860. The weapons' share stayed at 87.

**The enemy's own mitigation is counted, and it was not until 2026-08-16.** The target divided health by hits and applied nothing, so it answered how much health had to be removed rather than how much damage had to be dealt to remove it, and every offensive number fitted to it was 10.5% low. The average Common enemy is the mildest case: it carries less armor than anything else in the slice.

**That 87 is two one-handed weapons, not one weapon.** The target describes a **dual wielder**, decided by the project owner on 2026-08-15. Two one-handed weapons sum their base damage, as Dual Wielding below sets out, so the 87 is what the pair supplies between them. No single weapon supplies 87 and none is meant to: the strongest one-hander carries 45 and the smallest two-hander 130. The two strongest pairs sit either side of the figure, an Axe with an Axe at 90 and an Axe with a Sword at 85. (92 and 86 until each implicit became a whole number at +0, issue #2883: the Axe's stated 46 is 18 at +0 and 45 at +10.)

**The fit is close rather than exact, and the residual is stated rather than hidden.** Pair sums are whole numbers and the requirement is 87.16, so an Axe with a Sword lands about 2.5% under it and an Axe with an Axe about 3% over. The resulting damage per hit is 2,660.5 and 2,703 against the 2,679 target.

**Every other loadout is measured against that one, and being above or below it is not an error.** A two-handed weapon deals about 1.22 times the target, which is the two-handed multiplier working rather than a loadout breaking the target. **That 1.22 is not the 1.20 the two-handed section below states, and the two do not disagree**: this figure is the composed damage per hit divided by the 1,860 target, and that one is the ratio of the weapon brackets alone, which `sim/analyse_two_handed_multiplier.py` solves. They are different quantities and both are checked against their own source by `tools/tests/test_two_handed_advantage_matches_the_design.py`. A single one-handed weapon deals about 0.87 times it, and a one-handed weapon with a Shield deals the same 0.87 since a Shield adds no attack damage; both trade damage for a free hand or for block and armor.

`sim/cataclysm_sim/player_damage.py` composes all four loadouts from the gear and checks at import that the dual wielder still lands within five per cent of this target, so the declaration above cannot quietly stop being true.

  

Everything else follows from that one number rather than being set separately:

  

| Enemy at tier 8 | Non-critical strikes to kill |
| :-- | :-: |
| Common Imp | 0.8 |
| Common Hellhound | 1.9 |
| Elite Succubus | 3.9 |
| Elite Brute | 12.5 |
| Legendary Corrupted Sentinel | 19.8 |
| Herald Abyssal Warden | 122.3 |
| Cataclysm Boss Gatekeeper | 697.3 |

  

**Each of those counts that creature's own mitigation, and they used to count none of it.** They are hits of a basic attack, which is 100% of weapon damage; a Heavy slot skill deals 250% of it and a player fighting an Abyssal Warden is not using basic attacks. The four heavily armoured creatures moved the most because armour is what was missing: the Warden takes 122 basic attacks where the old figure said 45.

  

A Common enemy is the right thing to anchor on rather than a boss, because the spread between the two is 117 times and no single hits-to-kill figure suits both. Trash is what the player fights almost all of the time.

  

### **Prefixes and Suffixes**

Every piece has four affix slots, and they are **two prefixes and two suffixes**, drawn from separate pools. A stat that appears as a prefix never appears as a suffix.

  

**What this buys.** Without the split, four slots means four of whatever is strongest, and one item can carry a whole build. With it, every piece has to give something up, which is the trade that makes reading a drop interesting rather than arithmetic.

  

| Position | What it carries | Examples |
| :-- | :-- | :-- |
| Prefix | How big a character's numbers are | Health, mana, energy shield, armor, evasion, damage, spell damage, class resource |
| Suffix | How often, how fast, and how much gets through | Resistances, attack speed, critical strikes, penetration, regeneration, leech, block, movement speed, cooldown reduction, area of effect, magic find |

  

**Every affix is equally likely on any slot it is allowed on.** The affix table carries no weight column, so a pool of 80 and a pool of 84 differ only in that every entry in the larger one is slightly rarer.

  

**That dilution is accepted rather than solved, and its size is stated here.** When the first four minion affixes were added (issue #337), the worst-affected pool, the Weapon prefixes, went from 3 entries to 4, a third more crowded, and a Ring's prefixes went from 14 to 17. The table has grown since: it held 86 affixes before the three minion ailment chance suffixes of 2026-12-06 and holds 89 after them. Those three roll on Gloves, Necklace, Relic, Ring and Weapon, so they move only those five slots' suffix pools. Counted from `game/Data/Affixes.csv`, one entry for each row whose Allowed Slots names the slot, hybrids by their own position:

| Slot | Prefixes | Suffixes before | Suffixes after | More crowded by |
| :-- | --: | --: | --: | --: |
| Gloves | 13 | 17 | 20 | 18% |
| Necklace | 15 | 37 | 40 | 8% |
| Relic | 18 | 33 | 36 | 9% |
| Ring | 27 | 38 | 41 | 8% |
| Weapon | 12 | 29 | 32 | 10% |

The Gloves suffixes are the worst affected, because that pool is the smallest of the five. Last Epoch solves this class of problem by weighting, so plain increased minion damage is common while affixes scaling two things at once are rare, and this design cannot express that today.

  

**A weight column is the fix, and it is not urgent.** With no weights at all the pool has never expressed rarity for any affix, so the seven minion entries are a slightly larger instance of an existing gap rather than a new problem. It is worth doing before the pool grows much further.

  

### **One Affix Per Group**

The split above says which pool an affix is drawn from. It does not say what an affix may sit beside, and without a second rule a four-affix Masterful piece can roll **Flat maximum health** four times over. Slot restrictions do not help: every affix is restricted against the slot and against nothing else, least of all itself.



**The rule. An affix belongs to a group for every stat it grants, named by the stat and the kind together. One piece holds at most one affix from any group.**



**The group is derived from what the affix grants, not written on it.** Two affixes granting the same stat in the same kind are in the same group because they grant the same thing, so a new affix cannot be added without a group and two copies of one stat cannot be given different groups by mistake.



| Case | What the rule gives | Why |
| :-- | :-- | :-- |
| Flat and increased of one stat | Both may sit on one piece | Different kinds, so different groups. The design already says neither kind is strictly better and that is the reason for having both |
| A hybrid and one of its halves | Cannot sit on one piece | A hybrid grants each half at 70%, so the piece would carry the same stat twice |
| Two single-resistance rolls | May sit on one piece if they cover different damage types | The eight resistances are eight stats, so they are eight groups |
| An all-resistance roll | Excludes every other resistance affix on that piece | It occupies all eight resistance groups at once |
| A prefix and a suffix | Never collide | A stat that appears as a prefix never appears as a suffix, so the two pools share no group |



**Where the shape comes from.** Path of Exile calls this a **mod group**, and it is the only thing that makes two modifiers on one item mutually exclusive: a group is an identifier shared by one or more modifiers, and only one modifier from a group may exist on an item at a time. Path of Exile 2 keeps the rule and the name. Both games write the group onto each modifier by hand; this design derives it instead, which is the one deliberate difference.



**A hybrid excluding its own halves is the other deliberate difference.** Path of Exile 2 gives a hybrid modifier its own group, so a weapon there can carry both the pure and the hybrid version. That allowance concentrates far more here, because a piece has two prefix slots rather than that game's three, and because the point of a hybrid in this design is to commit a build to two stats at once rather than to deepen one.



**What it does not do.** It does not stop a stat appearing across several pieces. Capping a resistance takes roughly four affix slots and is meant to be spread over a set; the rule constrains one piece, not one character. (Roughly twelve until the whole-number affix ranges of issue #2883, whose all-resistances affix reaches 40 at tier 7 on +10 gear: 3.6 slots cap all eight at tier 8.)



### **Item Bases and Implicits**

Every slot is a **category**, not a single item. Each category contains several **bases**, and each base carries one or two **implicit** stats, its built-in stats. An implicit does not roll and cannot be changed. It is what the item **is**, so picking a base commits a character to a defensive layer or an offensive property before any affix is involved.

  

**There are 130 bases across the 11 slots: six for each of the ten armour and jewellery slots, and five for each of the 14 weapon types.** There were 55 until 2026-12-30, four or five a slot and one for each weapon type. The owner, 2026-12-25: "We also need 4-6 different bases for each type of item that comes with different affixes so bases will matter when gearing." The owner read the page of all 126 with their numbers on 2026-12-30 and answered its three questions "Yes, all three". The same evening they said yes to four more, the Casque, the Shawl, the Wrappings and the Footwraps, so that every armour slot has six: "ok, your recommendations on the bases work for me". `docs/DECISIONS.md` has both entries of that day.

  

**What a base is, and is not.**

- **Its built-in stats and nothing else.** A base favours no random stat: every helmet can roll everything a helmet can roll. Several bases give a stat their slot can never roll, which is what makes them worth hunting: cooldown reduction on a helmet, block chance on a belt.
- **No base is a better version of another.** Every base drops from difficulty tier 1 on, and none is outgrown. Upgrading the piece is what makes its built-in stats grow.
- **On a weapon, everything but the built-in stats belongs to the weapon type**: the attack rate, the basic attack and its reach, the sub-type, the damage type limit, the skills and the cells it takes in the bag. `tools/generate_datatables.py` refuses a base that differs from its type in one of them.
- **The new axes, greatswords and warhammers hit 11 to 13% less hard** than the Axe, the Greatsword and the Warhammer, and carry a second built-in stat for it. Those three are untouched and stay the hardest hitters of their types.
- **The 55 bases of before all stay, with their names.** Three weak ones are stronger, the Mantle, the Epaulets and the Cord, and none is weaker. A saved item holds its base's name and reads its built-in stats from the table, so everything a player owns keeps its base and is at least as good as before.
- **The forge turns a piece into another base of its kind**, Change Base, for 2 forge days, 500 base gold and 10 residue, and keeps everything else on it. Section VII's "What a Player Can Do at the Forge" has the rule.

  

**How to read the tables.** "+80 → 200" is 80 on a new piece and 200 on the same piece at +10. A built-in stat is a whole number at +0, and gear upgrade level multiplies it as it multiplies an affix, 2.5 times from +0 to +10, to the nearest whole number. A two-handed weapon's numbers are shown as worn, with its doubling counted. Penetration ignores that much of an enemy's resistance. Bold names are the 55 bases of before 2026-12-30.

  

#### **Armor and Jewelry Bases**

| Slot | Base | Built in, at +0 → at +10 | For whom |
| :-- | :-- | :-- | :-- |
| Head | **Helm** | +80 → 200 armor | you stand in front and take hits |
|  | **Hood** | +2 → 5% evasion | you would rather not be hit at all |
|  | **Circlet** | +22 → 55 energy shield, +4 → 10 shield refill a second | your energy shield is your life |
|  | **Visage** | +28 → 70 health, +2 → 5% crowd control resistance | big health, and you hate being stunned |
|  | Diadem | +3 → 8% cooldown reduction, +10 → 25 mana | your best skill is always on cooldown |
|  | Casque | +40 → 100 armor, +14 → 35 health | half armor, half health, for a build with neither |
| Chest | **Cuirass** | +176 → 440 armor | as much armor as one piece can hold |
|  | **Jerkin** | +3 → 8% evasion | dodging builds |
|  | **Vestment** | +48 → 120 energy shield, +10 → 25 shield refill a second | energy shield builds |
|  | **Hauberk** | +72 → 180 health | as much health as one piece can hold |
|  | **Carapace** | +88 → 220 armor, +36 → 90 health | half armor, half health, for a build with neither |
|  | Bonecoat | +36 → 90 health, +6 → 15% minion health | you lead minions and want them to live |
| Shoulders | **Pauldrons** | +66 → 165 armor | armor builds |
|  | **Mantle** | +2 → 5% evasion | dodging builds |
|  | **Epaulets** | +3 → 8 health a second | long fights without a break |
|  | **Spaulders** | 4 → 10% of each hit thrown back | you want to be hit and pay it back |
|  | Amice | +20 → 50 energy shield, +4 → 10 shield refill a second | energy shield builds |
|  | Shawl | +10 → 25% minion damage | minion builds |
| Gloves | **Gauntlets** | +52 → 130 armor | tanks who give up damage here |
|  | **Grips** | +4 → 10% attack speed | basic attacks and spinning skills |
|  | **Handwraps** | +2 → 5% critical chance | critical strike builds |
|  | **Vambraces** | +5 → 13 damage | everyone early, and big slow hits |
|  | Bindings | +10 → 25% minion damage | minion builds |
|  | Cerements | +4 → 10% damage over time | burn, bleed and poison builds |
| Pants | **Greaves** | +100 → 250 armor | armor builds |
|  | **Leggings** | +2 → 5% evasion | dodging builds |
|  | **Kilt** | +52 → 130 health | health builds |
|  | **Trousers** | +26 → 65 energy shield, +5 → 13 shield refill a second | energy shield builds |
|  | Faulds | 2 → 5% less damage taken | you have plenty of armor and health already |
|  | Wrappings | +26 → 65 health, +6 → 15% minion health | you lead minions and want them to live |
| Boots | **Sabatons** | +58 → 145 armor, +2 → 5% movement speed | armor builds |
|  | **Treads** | +5 → 13% movement speed | speed above all |
|  | **Striders** | +1 → 3% evasion, +3 → 8% movement speed | dodging builds |
|  | **Sollerets** | +32 → 80 health, +2 → 5% movement speed | health builds |
|  | Slippers | +16 → 40 mana, +3 → 8% movement speed | casters who run dry |
|  | Footwraps | +2 → 5% movement speed, +3 → 8% minion attack speed | minion builds |
| Belt | **Girdle** | +52 → 130 health | health builds |
|  | **Sash** | +24 → 60 mana | mana for auras and costly skills |
|  | **Cord** | +4 → 10 health a second | long fights without a break |
|  | **Cinch** | +60 → 150 armor | armor builds |
|  | Baldric | +3 → 8% block chance | shield bearers, block builds |
|  | Purse | +6 → 15% magic find | treasure hunters |
| Ring | **Band** | +4 → 10 damage | anyone who hits; strongest early |
|  | **Signet** | +6 → 15% critical damage | critical strike builds, late |
|  | **Loop** | +24 → 60 health | anyone who dies too often |
|  | **Circle** | +12 → 30 mana, +1 → 3 mana a second | casters who run dry |
|  | Coil | +8 → 20% minion damage | minion builds |
|  | Halo | +16 → 40 energy shield, +3 → 8 shield refill a second | energy shield builds |
| Necklace | **Amulet** | +24 → 60 mana | mana for auras and costly skills |
|  | **Pendant** | +2 → 5% critical chance | critical strike builds |
|  | **Torc** | +38 → 95 health | health builds |
|  | **Locket** | +22 → 55 energy shield, +4 → 10 shield refill a second | energy shield builds |
|  | Talisman | +4 → 10% minion attack speed | minion builds |
|  | Charm | +4 → 10% longer damage over time | burn, bleed and poison builds |
| Relic | **Idol** | +11 → 28% critical damage | critical strike builds |
|  | **Fetish** | +4 → 10% area | you fight whole packs at once |
|  | **Reliquary** | +4 → 10% cooldown reduction | your best skill is always on cooldown |
|  | **Effigy** | +4 → 10% faster damage over time | burn, bleed and poison builds |
|  | Totem | +14 → 35% minion damage | minion builds |
|  | Codex | +14 → 35% spell damage | spell casters |

  

**Every slot of armour and jewellery offers six bases**, so picking one is a choice, and each of the six looks the gear is made in can be a whole outfit.

  

#### **Weapon Bases**

A weapon carries two things no other item has: a physical **sub-type**, and a limit on **how many damage types it can hold**. Both belong to its weapon type, with its hands and its attack rate.

  

**The Max Damage Types column below is a limit, not a count.** A one-handed weapon can hold at most four damage types; a two-handed weapon at most eight. How many a particular weapon actually holds is rolled when it drops.

  

| Weapon type | Hands | Sub-Type | Max Damage Types | Attacks/sec |
| :-- | :-: | :-: | :-: | :-: |
| Sword | 1 | Slashing | 4 | 1.30 |
| Dagger | 1 | Piercing | 4 | 1.50 |
| Axe | 1 | Slashing | 4 | 1.25 |
| Fist | 1 | Blunt | 4 | 1.45 |
| Wand | 1 | Magic | 4 | 1.35 |
| Whip | 1 | Slashing | 4 | 1.40 |
| Shield | 1 | Blunt | 4 | 1.20 |
| Crossbow | 1 | Piercing | 4 | 1.35 |
| Greatsword | 2 | Slashing | 8 | 1.25 |
| Greataxe | 2 | Slashing | 8 | 1.28 |
| Spear | 2 | Piercing | 8 | 1.35 |
| Staff | 2 | Magic | 8 | 1.30 |
| Two-Handed Crossbow | 2 | Piercing | 8 | 1.30 |
| Warhammer | 2 | Blunt | 8 | 1.20 |

  

**Each weapon type has five bases.** The first of each is the one the type had before, and it is the one a weapon type stands for wherever no item is named: a new character's weapon, a film's, a practice command's. A skill's damage reads the weapon that is worn.

  

| Weapon type | Base | Built in, at +0 → at +10 | For whom |
| :-- | :-- | :-- | :-- |
| Sword | **Sword** | +16 → 40 damage, +2 → 5% attack speed | steady, quick basic attacks |
|  | Broadsword | +16 → 40 damage, +3 → 8% area | packs |
|  | Falchion | +16 → 40 damage, +4 → 10% critical damage | critical strikes |
|  | Flayer | +16 → 40 damage, +3 → 8% damage over time | bleed and burn |
|  | Rune Sword | +16 → 40 damage, +2 → 5% cooldown reduction | skills over basic attacks |
| Dagger | **Dagger** | +10 → 25 damage, +3 → 8% critical chance | critical strikes |
|  | Stiletto | +10 → 25 damage, +2 → 5% penetration | enemies with high resistances |
|  | Kris | +10 → 25 damage, +6 → 15% damage over time | poison and burn |
|  | Dirk | +10 → 25 damage, +4 → 10% attack speed | pure speed |
|  | Athame | +10 → 25 damage, +4 → 10% cooldown reduction | skills and traps more often |
| Axe | **Axe** | +18 → 45 damage | the hardest single one-handed hit |
|  | Hatchet | +16 → 40 damage, +2 → 5% attack speed | faster basic attacks |
|  | Cleaver | +16 → 40 damage, +3 → 8% damage over time | bleed |
|  | Bearded Axe | +16 → 40 damage, +1 → 3% penetration | enemies with high resistances |
|  | Reaver | +16 → 40 damage, 1 → 3% of damage back as health | healing while you fight |
| Fist | **Fist** | +12 → 30 damage, +4 → 10% attack speed | pure speed |
|  | Knuckles | +12 → 30 damage, +8 → 20% critical damage | critical strikes |
|  | Claws | +12 → 30 damage, +5 → 13% damage over time | bleed and burn |
|  | Cestus | +12 → 30 damage, +4 → 10% area | packs |
|  | Blood Wraps | +12 → 30 damage, 1 → 3% of damage back as health | healing while you fight |
| Wand | **Wand** | +15 → 38 damage, +7 → 18% spell damage | pure spell damage |
|  | Bone Wand | +15 → 38 damage, +8 → 20% minion damage | minions |
|  | Focus Wand | +15 → 38 damage, +8 → 20% critical damage | critical strikes |
|  | Ember Wand | +15 → 38 damage, +5 → 13% damage over time | burning ground and burns |
|  | Siphon Wand | +15 → 38 damage, 1 → 3% of damage back as mana | never out of mana |
| Whip | **Whip** | +13 → 33 damage, +5 → 13% area | packs |
|  | Scourge | +13 → 33 damage, +5 → 13% damage over time | bleed and burn |
|  | Barbed Lash | +13 → 33 damage, 1 → 3% of damage back as health | healing while you fight |
|  | Chain Whip | +13 → 33 damage, +2 → 5% penetration | enemies with high resistances |
|  | Quicklash | +13 → 33 damage, +4 → 10% attack speed | pure speed |
| Shield | **Shield** | +5 → 13% block chance, +104 → 260 armor | block and armor in balance |
|  | Tower Shield | +3 → 8% block chance, +160 → 400 armor | armor first |
|  | Buckler | +4 → 10% block chance, +3 → 8% evasion | dodge first, block second |
|  | Spiked Shield | +4 → 10% block chance, 6 → 15% of each hit thrown back | pay back every hit |
|  | Kite Shield | +4 → 10% block chance, +40 → 100 health | health builds |
| Crossbow | **Crossbow** | +15 → 38 damage, +8 → 20% critical damage | critical strikes |
|  | Repeater | +15 → 38 damage, +3 → 8% attack speed | faster shots |
|  | Arbalest | +15 → 38 damage, +2 → 5% penetration | enemies with high resistances |
|  | Barbed Crossbow | +15 → 38 damage, +5 → 13% damage over time | bleed and poison |
|  | Trapper's Crossbow | +15 → 38 damage, +3 → 8% cooldown reduction | traps and skills more often |
| Greatsword | **Greatsword** | +62 → 155 damage | the plain hard hit |
|  | Claymore | +54 → 135 damage, +6 → 15% area | packs |
|  | Flamberge | +54 → 135 damage, +6 → 15% damage over time | bleed and burn |
|  | Executioner's Sword | +54 → 135 damage, +8 → 20% critical damage | critical strikes |
|  | Zweihander | +54 → 135 damage, +4 → 10% attack speed | a faster swing |
| Greataxe | **Greataxe** | +58 → 145 damage, +18 → 45% critical damage | critical strikes |
|  | Headsman's Axe | +58 → 145 damage, +4 → 10% penetration | enemies with high resistances |
|  | Moon Axe | +58 → 145 damage, +10 → 25% area | packs |
|  | Bonecleaver | +58 → 145 damage, +16 → 40% minion damage | fights beside minions |
|  | Gorefeast | +58 → 145 damage, 2 → 5% of damage back as health | healing while you fight |
| Spear | **Spear** | +52 → 130 damage, +4 → 10% penetration | enemies with high resistances |
|  | Partisan | +52 → 130 damage, +10 → 25% area | packs |
|  | Harpoon | +52 → 130 damage, +10 → 25% damage over time | bleed and burn |
|  | Pike | +52 → 130 damage, +16 → 40% critical damage | critical strikes |
|  | Glaive | +52 → 130 damage, +6 → 15% attack speed | faster thrusts |
| Staff | **Staff** | +52 → 130 damage, +26 → 65% spell damage | pure spell damage |
|  | Crook | +52 → 130 damage, +20 → 50% minion damage | minions |
|  | Censer Staff | +52 → 130 damage, +12 → 30% damage over time | burn and poison |
|  | Crosier | +52 → 130 damage, +10 → 25% area | packs |
|  | Runestaff | +52 → 130 damage, +8 → 20% cooldown reduction | your best skill is always on cooldown |
| Two-Handed Crossbow | **Two-Handed Crossbow** | +52 → 130 damage, +6 → 15% critical chance | critical strikes, low chance so far |
|  | Windlass Crossbow | +52 → 130 damage, +6 → 15% attack speed | faster shots |
|  | Siege Crossbow | +52 → 130 damage, +10 → 25% area | packs |
|  | Rampart Crossbow | +52 → 130 damage, +4 → 10% penetration | enemies with high resistances |
|  | Wallbow | +52 → 130 damage, +16 → 40% critical damage | critical strikes, already high chance |
| Warhammer | **Warhammer** | +68 → 170 damage | the hardest-hitting weapon of all |
|  | Maul | +60 → 150 damage, +6 → 15% area | packs |
|  | Ram's Head | +60 → 150 damage, +2 → 5% penetration | enemies with high resistances |
|  | Morning Star | +60 → 150 damage, +6 → 15% damage over time | burn and bleed |
|  | Bell Hammer | +60 → 150 damage, +4 → 10% cooldown reduction | skills over basic attacks |

  

**A weapon base is held with the model of its weapon type** until it has one of its own (Item Rarities, "It also sets the model count"), and a skill that throws, buries or plants the weapon shows that model.

  

**Neither how many damage types a weapon holds, nor which ones, is a property of the base.** Both are decided when the item drops. Section IV says loot is biased toward the Cataclysm being fought, which is what decides *which* types fill them. The base says only the most it could ever hold.

  

**No difficulty tier caps the count.** A weapon rolls from one damage type up to the lower of its own limit and the number of damage types that have skills for its weapon type (Damage Types and Skill Availability, section V), at any tier: a one-handed weapon up to four, a two-handed weapon up to eight where that many are designed. The owner removed the tier cap on 2026-10-25: a character is already gated by its level in how many class points it can spread across the trees a weapon opens, and a weapon carrying several damage types is for when a player has a really good weapon and needs access to other classes without crafting a whole new one.

  

| Weapon | Most damage types, at any tier |
| :-- | :-: |
| One one-hander | 4 (3 on a Shield) |
| One two-hander | 7 on a Staff or Spear, 6 on a Greatsword or Warhammer, 4 on a Greataxe, 3 on a 2H Crossbow |
| Two one-handers, dual wielding | 8 |

These are the most once every pairing the design allows has its skills. Until then a weapon holds at most as many as have skills for it.

  

**Dual wielding is still the primary route to multiclassing that section V describes, and the designed damage types are what make it so.** The raw limits look tied — two one-handers reach eight damage types and a two-hander's base limit is also eight — but the Damage Types and Skill Availability table above restricts which damage types each weapon type may carry at all, and no two-handed weapon is designed for all eight: the Staff and Spear reach seven, the Greatsword and Warhammer six, the Greataxe four and the 2H Crossbow three. So a single two-hander never reaches eight, at any tier, while a dual wielder can hold all eight at any tier. Dual wielding leads by at least one type at every tier and is never matched. Every damage type present unlocks that type's three class trees, while the two-hander stays ahead on raw damage throughout. (Corrected 2026-09-14, issue #875: this said a two-hander catches up at tier 8. Rewritten 2026-10-25, when the owner removed the tier cap: it said the tier cap made it so, that a dual wielder held all eight from tier 4, and that the Spear reached six.)

  

### **A Two-Handed Weapon Is Worth Double, Per Implicit and Per Affix**

A two-handed weapon multiplies **both** its implicit values and every affix rolled on it by **2**. The weapon table above shows a two-handed weapon's built-in stats as worn, with the doubling counted: a Greatsword supplies 62 flat damage at +0 and 155 at +10, and a flat damage affix on it is worth twice what the same affix is worth on an Axe. (This sentence said "the stated ones ... 156" until the 126 bases of 2026-12-30; 156 was twice the 78 the sheet states, and the game has given 155 since each implicit became a whole number at +0, issue #2883: 31 at +0 for one hand, doubled, times 2.5.)

  

**The figure is derived, not chosen.** A dual wielder carries two weapons with four affix slots each, so eight against a two-hander's four. Two is the multiplier that makes the two loadouts worth the same in affixes.

  

**Section VII already requires that equality.** It states that two one-handed weapons count as one equipped piece for Power Score so that dual wielding is not worth free Power Score. The rating model deliberately scores both loadouts the same, so whichever side had the larger affix budget would be carrying power its rating does not count.

  

**It has to reach the implicits, not only the affixes.** Two one-handed weapons **sum** their base damage, so an Axe and a Sword give 85 against a Greatsword's stated 78. With the affix half alone the two-hander would lose on damage while also holding one fewer damage type, which makes it strictly worse. Reaching the same damage advantage through the affix half alone needs a multiplier of 2.90, which would hand the two-hander 11.6 affix slots-worth on the weapon against the dual wielder's 8 — the same free power the rule above forbids, pointed the other way. `sim/analyse_two_handed_multiplier.py` solves that figure and `sim/tests/test_analysis_scripts.py` holds the comment in `sim/cataclysm_sim/affixes.py` to it.

  

With the multiplier applied to both, a two-handed weapon deals about **1.20 times** the damage per hit and about **1.14 times** the damage per second (1.29 and 1.22 until the larger flat damage affix of issue #2883 made the affixes a bigger share of both brackets), and the dual wielder holds a fourth damage type and a wider spread of affixes.

  

### **What a Dual Wielder Has**

|  | Two-handed | Dual wielding | One-handed alone |
| :-- | :-: | :-: | :-: |
| Equipped pieces | 18 | 19 | 18 |
| Affix slots | 72 | 76 | 72 |
| Damage types | 3 | 4 | 2 |
| Weapon affix slots, in one-handed terms | 8 | 8 | 4 |
| Gem sockets in both hands | 6 | 6 | 3 |

A Shield counts as the second one-handed weapon in the middle column: it brings
the nineteenth piece, its four affix slots and its three sockets, and no damage.

  

**Both weapons' base damage is summed.** One attack deals the damage of both.

  

**Attack speed is the average of the two weapons.** Not the sum, and not the slower. This is what stops summed damage becoming a strict advantage: a dual wielder deals more per swing than either weapon alone but does not also swing at the faster weapon's rate.

  

**There is no defensive penalty for dual wielding.** Some games in the genre charge one; this design does not.

  

**The Shield is the one weapon whose base defends.** Section V lists it among the one-handed weapons. It grants block chance and armor and no attack damage at all, which makes it the one weapon a hand can hold that adds nothing to a hit — so a character holding one is dual wielding for slots and sockets while forgoing a second weapon's damage. No other weapon base grants health, energy shield, armor, evasion, block or damage reduction, and no weapon can **roll** any of those as an affix.

  

### **Hybrid Affixes**

One roll granting two stats, each at **70%** of what the single affix for that stat gives. That is the same ratio the two-resistance affix already has against the single-resistance one.

  

A hybrid is worth 1.4 affixes spread across two stats, where a single affix is worth 1.0 concentrated in one. So it wins a slot when a build needs both and loses when it needs one badly.

  

**A hybrid starts at tier 3.** At tier N it grants each half at that half's tier N - 2, and there is no tier below 1, so a hybrid at tier 1 or 2 would be worth exactly what it is at tier 3. A drop, the chosen-affix craft and the empire tree's Rough Draft make none below tier 3. **Added at the forge it costs what the three steps cost:** the addition and the raises from 1 to 2 and from 2 to 3, so 35 residue, 6 base days, 750 base gold, one Schematic Fragments and two Potency Crystals. Affix Shifting keeps the tier of the affix it replaces, so an affix below tier 3 never becomes a hybrid (issue #2915, the coordinating session, 2026-12-21).

  

Prefix hybrids pair defensive layers: health and armor, health and energy shield, armor and evasion, evasion and energy shield, mana and energy shield, and increased health and armor. Suffix hybrids pair stats a single build wants together: attack speed and critical strike chance, critical strike chance and multiplier, health and mana regeneration, penetration and critical strike multiplier, block chance and crowd control resistance, and magic find with loot quantity.

  

**A hybrid can never appear on a slot one of its halves could not.**

  

### **Ailment Affixes**

A chance to apply an effect on hit. These grant no number on the character sheet; what they grant is a chance, and the effect is defined in the status effect data.

  

| Affix | T7 Chance | Kind | Same effect as gem |
| :-- | :-: | :-- | :-- |
| Chance to bleed | 15% | Damage over time | Of Rending |
| Chance to poison | 25% | Damage over time | Of The Viper |
| Chance to disease | 20% | Damage over time | Of Rot |
| Chance to apply void splinter | 15% | Damage over time | Of The Abyss |
| Chance to necrose | 15% | Damage over time | Of Wasting |
| Chance to burn | 15% | Damage over time | Of Embers |
| Chance to madden | 15% | Weakening effect | Of Madness |
| Chance to cripple | 15% | Weakening effect | Of Maiming |
| Chance to weaken | 15% | Weakening effect | Of Withering |
| Chance to shred | 15% | Weakening effect | Of Shredding |

  

**Each of these is five points above the gem that applies the same effect.** A gem states its own starting chance — the one applying poison starts at 20%, the one applying disease at 15%, and the rest at 10% — and the affix is that number plus five. This is what makes the chance on a new ailment a derivation rather than a fresh choice.

  

**These roll on weapons, necklaces, relics and rings only.** An ailment affix only makes sense where a hit comes from, so no armor piece carries one.

  

**The gem stays the stronger source.** A gem applying bleed reaches 150% chance at Cataclysmic rarity against this affix's 15% at top tier, so a socket is still where an ailment build lives. Having both means a build that wants an ailment can chase it two ways, and one that wants it badly can do both.

  

### **Affixes Are Restricted by Gear Slot**

An affix cannot appear on every piece. Without restrictions every slot is interchangeable and gearing has no puzzle in it.

  

| Family | Slots | Where |
| :-- | :-: | :-- |
| Damage | 48 | Weapon, Rings, Relic, Necklace, Gloves |
| Health and armor | 56 | Head, Chest, Shoulders, Belt, Pants, Boots, Rings |
| Resistance | 68 | Everything except the Weapon |

  

**Rings are in every list on purpose.** There are eight of them, so they are the flexible slots a build uses to fix whatever it is short of, which is what makes them worth chasing. Capping eight resistances is the hardest defensive requirement, so resistance is the least restricted; damage is the most.

  

**A weapon defends nothing.** No health, energy shield, armor, evasion, block, damage reduction or resistance can appear on it, as an affix or as an implicit.

  

**Every slot can fill all four of its affix slots.** A slot with fewer available prefixes than it has prefix slots would roll duplicates or blanks, so each is checked against both pools separately.

  

### **What Affixes Do Not Grant**

**Gear can grant primary attributes.** An earlier version of this section said it could not, on the grounds that the design gives one attribute point per level and the Maw consumes items and enemies for more, so gear granting them would be a new mechanic rather than a filled gap. That was reversed on 2026-08-04: attributes must be slottable on gear.

  

**The Maw is still a source, so an attribute affix is priced against both.** A character's attribute points come from levelling, from the Maw, and now from gear. An attribute affix competes with what the Maw already gives, not only with the hundred points a character earns by reaching level 100.

  

**Each of the eight primary attributes has exactly one affix, and it is a percentage increase.** Gear does not grant attribute points. It increases the attribute the character already has.

  

That is the whole point of the design. An attribute affix is worth little to a character spread across several attributes and a great deal to one that has specialised, so it rewards a decision the player already made rather than handing everyone the same value. A flat version would do the opposite, which is why there is none.

  

**An attribute is always a whole number of points, rounded to the nearest.** A percentage of a whole number is not one — 33 Spirit with a top-tier +12% Spirit affix is 36.96 — so the result is rounded, and it is rounded in the maths and not only on the character screen. See "How an Attribute Rounds" below.

  

**They are suffixes, and no hybrid grants one.** One attribute per affix, never two.

  

**Which slots each one rolls on follows the stats it drives**, rather than being chosen separately. Ferocity drives critical strike and Efficacy drives area of effect, both of which already roll on a weapon, so those two can appear on a weapon. Vitality drives health and Constitution drives armour, which do not roll on weapons, so those two cannot. That keeps a weapon offensive without needing a rule of its own.

  

**No ordinary affix is a "more" multiplier.** An affix is flat or increased. Multiplicative sources come from gems, passive tree nodes and enchantments, as section IV states. Every node in a passive tree may carry one, not only its keystones, because a node is chosen and paid for out of a fixed point budget; a gear affix is rolled, which is why gear is the one place the wording is refused.

  

## **Enchantment System**

### **Overview**

Enchantments are high-power modifiers available only on Legendary and above items. Each item holds up to 4 regular affixes and, in slots of their own, up to 4 enchantments (the owner's ruling of 2026-12-09, "Build 4+4 as is"). An enchantment costs no affix; what a player weighs is its drawback against its benefit. Until 2026-12-09 the four slots were shared, and a player chose between enchantments and standard affixes.

  

### **How Enchantments Roll**

Most enchantments are tag-based, which keeps the loot pool manageable while still feeling relevant to builds. Skill-specific enchantments also exist: each changes how one weapon skill behaves, and reaches only that skill because it requires the skill's weapon, damage type and slot tags together. They roll on weapons and rings and on nothing else (the owner, 2026-12-03: "skill specific enchantments on weapons and rings. That should provide enough slots for a real build."). Neither slot loses the generic enchantments; each gives a higher chance to the skill-specific ones it favours ("rings and weapons should still be able to roll the more generic enchantments, they should just have a higher chance to roll enchantments based on your available skills"). A weapon favours the skills of its own weapon type and of the damage types it carries (issue #2882: "if a demonic whip drops, it will only roll skill enchantments for demonic whip skills"). A ring favours the skills of the weapon type and damage type of each weapon held when it drops ("both weapons count"), and with no weapon held it favours none ("no weapon held means no skill bias"). An aura's skill-specific enchantments are favoured by a weapon of the aura's damage type ("aura enchantment favored by a weapon of it's damage type"). A ring can also roll a skill-specific enchantment for a skill the player does not hold, at a lower than normal chance ("A ring can, but it should be a lower than normal chance. To inspire the player making a new build"). A ring favours the auras of the held weapons' damage types (the owner, 2026-12-04: "Yes they should"). **How the favour is drawn (#2882, built 2026-12-04).** The weight band is drawn first, exactly as below, so the favour never changes how often a weight comes up. Inside the band, a generic enchantment weighs 1 and a skill-specific one the item favours weighs 4. A skill-specific enchantment the item does not favour weighs 1/32 on a ring and nothing on a weapon, so a weapon never rolls another weapon's skills, as #2882 says. A ring with no weapon held draws every skill-specific enchantment at 1/32. The forge's imprint follows the same rule, reading the weapons the crafter holds. The figures 4 and 1/32, the no-weapon ring and the forge are the coordinating session's judgement rather than rulings, and the two figures are tuned in play; `docs/DECISIONS.md` holds the reasons and the research. Their design pool is `docs/Skill_Enchantments.md`; a row from it enters the game only when it is built. Each enchantment has one or more tags. **A NEGATIVE IS NEVER MILDER THAN THE POSITIVE IT IS PAIRED WITH.** The project owner ruled on 2026-09-07 that the weight column exists "to determine what benefits go with what negatives … to ensure you can't get the most powerful benefits with negatives that barely do anything", and chose a floor rather than an exact match:

| Positive's weight | Negative may be |
| :-: | --- |
| 1 | weight 1 only |
| 2 | weight 1 or 2 |
| 3 | weight 1, 2 or 3 |
| 4 | any weight |

So a strong positive is never bought cheaply, and a modest positive can still arrive with a severe drawback — a genuinely cursed low-value item, which happens on about 0.9% of pairs and is intended rather than a leak.

**Why this replaced an earlier rule, so nobody restores it.** This section used to pair the two halves by rolling them independently, while promising in the same sentence that a strong positive was not guaranteed a weak negative. Measured on the 334 positive and 182 negative rows a chest piece can draw, as those rows were weighted on 2026-09-07, independent rolls gave a weight 1 positive a milder drawback **99.2%** of the time — so the mechanism defeated the goal written beside it. The goal is what survived. `docs/DECISIONS.md` holds the full history.

  

**A TAG SAYS WHAT AN ENCHANTMENT AFFECTS, NOT WHICH ITEM IT MAY SIT ON.** The project owner ruled this on 2026-09-07. This paragraph used to say tags "determine which items it can appear on", which contradicted the tag categories listed below — element, skill type, stat, keyword and trigger tags all describe an effect's subject — and contradicted the data: of the 574 enchantments written, **three** carry an item slot tag. So an enchantment is normally eligible for every slot, and its tags decide which of a character's skills and stats it reaches, exactly as the Skill Tags section describes for skills.

  

**The exception is the `Item.Slot.` tag, and it binds.** An enchantment carrying one may appear only on those slots. The three that carry one are all `Item.Slot.Weapon` and all three are statements about a weapon — "This weapon has 2-4 damage types" cannot sit on a belt. Writing a new enchantment that only makes sense on one kind of piece means giving it that tag; writing one without a slot tag puts it on everything.

  

**One enchantment is a positive and a negative together, filling one slot.** Ruled by the project owner on 2026-09-07. The weight table above already described each weight as an effect *and* a consequence. The two halves are drawn from two separate pools of different sizes, so a pair is made when the item rolls rather than authored in the sheet: the positive's weight is drawn first, and the negative is then drawn from the weights the floor above allows.

  

**A weight is four times as common as the weight below it: 1, 4, 16, 64.** Ruled by the project owner on 2026-09-07, weight 1 being the rarest. The ordering was already stated; the steepness was not, and it is a tuning value expected to be retuned rather than a derived one. The reasoning given was that enchantments are described as high-variance build-defining modifiers, so a weight 1 should be a genuinely rare find rather than a mild preference.

  

**A range rolls once, when the enchantment is put on the item, and the item keeps it.** Ruled by the project owner on 2026-09-11: "When an enchantment is put on an item, it rolls a value evenly inside its range and keeps it, and the hover text shows it. Upgrading the item from +0 to +10 does not change it." 385 of the 575 enchantments state a range such as "10%-30%". Every value the range can be written as is equally likely, at the precision it is written in, so "10%-30%" gives any whole number from 10 to 30. The hover text shows that number in place of the range, and the character's stat receives the same number. Each half of an enchantment rolls once, so a half that states two ranges rolls high or low on both together. `docs/DECISIONS.md` holds the reasoning.

  

|  |  |
| :-: | :-: |
| **UNIQUE PER CHARACTER** | Each enchantment can only appear once across all of a player's equipped gear. You cannot equip the same enchantment on multiple pieces. This prevents degenerate stacking of powerful effects (e.g. equipping '50% increased HP' on every ring slot), keeps the power ceiling consistent, and makes build assembly a genuine puzzle — players must find a complementary set of enchantments rather than farming one great roll repeatedly. |

  

The weight system governs rarity and balance simultaneously. Weight 1 enchantments are rare and very powerful. Weight 4 enchantments are common and modest. **A weight 1 positive always comes with a weight 1 negative — extremely powerful and extremely costly.** That was described here as a theoretical possibility while the two halves rolled separately; it is now what a weight 1 pair is, because weight 1 is the only weight its drawback may be drawn from.

**How often each weight comes up: 1, 4, 16, 64 for weights 1 to 4**, so over the whole table a positive's weight is drawn at 1.2%, 4.7%, 18.8% and 75.3%. The project owner ruled the step of four on 2026-09-07. Each row is drawn by **its band's frequency shared over the rows the whole table writes at that band**, so the four bands' totals do not move when rows are added to the sheet. Pricing each row at 1, 4, 16 or 64 itself — which the first implementation did — made a "Moderate" weight 3 positive and a "Common" weight 4 one equally likely, because four times as many weight 3 rows were written as weight 4 ones and that cancelled the step exactly. The step is a tuning value and is expected to be retuned against real play.

**Each enchantment rolls only on the gear slots of the affix that changes the same thing** (the owner's request of 2026-12-17): damage on weapons, gloves, rings, necklaces and relics; evasion on helms, chests, shoulders, gloves, pants, boots and rings. A drawback rolls where the thing it hurts rolls. Sets roll on any piece, skill and aura enchantments on weapons and rings, and "Sockets on this equipment fit any gem type" on any piece. So one slot's bands come up in proportion to the rows it can draw: on a chest, positives come up at 3.1%, 3.6%, 16.8% and 76.5%, and every weight 4 row there is drawn more often than every weight 3 row. Until 2026-12-17 a band was drawn first and then a row inside it; `docs/DECISIONS.md` has the change.

**How many rows are written at each weight follows how often that weight is drawn** (the table below is from 2026-09-08, before slot-specific enchantments). Weight 4 is drawn 64 times as often as weight 1, so it needs at least as much written at it, and until 2026-09-08 it had the least: 28 positive rows carried 75.3% of appearances while 154 rows at weight 2 carried 4.7%. The rows were redistributed under issue [#1458](https://github.com/sdubois777/Cataclysm/issues/1458), moving 376 of them between weights and changing no frequency, no wording and no count of rows. For a chest piece:

| Weight | Share of positives | Positive rows | Share of negatives | Negative rows |
| :-: | --: | --: | --: | --: |
| 1 | 1.2% | 11 | 3.9% | 8 |
| 2 | 4.7% | 53 | 10.9% | 23 |
| 3 | 18.8% | 119 | 28.5% | 72 |
| 4 | 75.3% | 151 | 56.7% | 79 |

A weapon draws from three more positive rows, one each at weights 1, 2 and 3.

**A weight is a strength tier, so a row cannot be moved on its count alone.** A positive moved down becomes commoner and also cheaper, because its negative is drawn at its own weight or harsher. Every move made under #1458 was a judgement about what the row does against the four definitions in the table below, and `docs/DECISIONS.md` records the rules used. **Adding a row means picking the weight its effect belongs at**, not the weight that needs filling.

**The positive side is still short of proportionate and that is deliberate.** Row counts exactly proportionate to the draw would be 4, 16, 63 and 254. Reaching 254 at weight 4 would mean calling about a hundred rows "modest effect, minor drawback" that are not, so the remaining gap is closed by writing new weight 4 positives rather than by moving more. The negative side is close to proportionate at 8, 23, 72 and 79 against 7, 20, 52 and 103.

**The negative's weight is then drawn on the same ladder, restricted to the weights the floor allows.** A weight 2 positive takes a weight 2 negative 80% of the time and a weight 1 negative the other 20%. **This distribution is derived from the floor rather than chosen**, and it is not the same as the positive's: every positive tier can reach a weight 1 negative, while only the top tier can reach a weight 1 positive.

| Weight | Share of positives | Share of negatives |
| :-: | --: | --: |
| 1 | 1.2% | 3.9% |
| 2 | 4.7% | 10.9% |
| 3 | 18.8% | 28.5% |
| 4 | 75.3% | 56.7% |

**So severe drawbacks appear 3.3 times as often as the powerful benefits that would justify them.** That is a consequence of the floor and not a decision anybody took; it is recorded here so a later reader does not mistake it for one.

  

| Weight | Rarity / Power Level |
| :-: | :-: |
| 1 | Rare — very powerful effect, severe consequence |
| 2 | Uncommon — strong effect, significant drawback |
| 3 | Moderate — solid effect, manageable drawback |
| 4 | Common — modest effect, minor drawback |

**Every enchantment's Weight is a rarity from this table, a set's included. A set row carries the weight 1, and its set number, 5 to 18, sits in a column of its own** (Positive Set and Negative Set on the Enchantments sheet; `SetId` in the generated tables). Weight 1 states what the draw does with a set: the project owner ruled on 2026-09-08 that sets are drawn "in the same bucket as t1 enchantments", so each set a slot can carry is one more option in the weight 1 band. The ordinary draw never offers a Set row on its own, by the row's type. **A weight of 0 on an ordinary row retires it**: the row stays in the sheet, an item that already carries it keeps it, and the draw never offers it again. **A benefit marked `yes` under "Waits For Its Look" reaches no player yet** (ruled by the coordinating session, 2026-12-23): its effect is not drawn in the game, so no drop rolls it, dismantling does not teach it and no forge offers it; it counts for no weight's share until the mark comes off. Until 2026-11-17 a set row's Weight column held its set number instead; the project owner's ruling of 2026-09-07 on issue #1443 moved the number out.

  

### **Enchantment Tag Categories**

Enchantments are organized by the following tag types, with multiple enchantments per tag:

  - Element tags (Element.War, Element.Demonic, etc.) — affect all skills of that damage type
  - Skill type tags (Type.Strike, Type.Projectile, Type.Deployable, Type.Channel, etc.)
  - Stat tags (Stat.Offense.Global, Stat.Defense.Armor, Stat.Recovery.Leech, etc.)
  - Keyword tags (Keyword.DoT.Bleed, Keyword.CC, etc.)
  - Trigger tags (Trigger.OnKill, Trigger.OnHit, Trigger.LowLife, etc.)
  - Set tags — guaranteed paired bonuses for named set items

  

### **Set Enchantments**

A set is an enchantment, not an item. An item that rolls a set enchantment becomes a piece of that named set, and the set's 2-piece, 6-piece and 10-piece bonuses turn on according to how many equipped items carry it. Set positive and negative rolls are paired and guaranteed — a set brings its own drawback rather than drawing one from the ordinary pool. Sets are the highest-power itemization option in the game and represent the endgame loot chase.

  

**A set's drawback is applied once for the whole set and does not stack.** Wearing six pieces of a set does not apply its drawback six times. The project owner ruled it on 2026-09-08: "The set downsides are applied once, for the entire set. It doesn't stack." The alternative would make a percentage drawback unpayable at the 10-piece threshold — ten pieces of Archon's Aegis applying "movement speed reduced by 10%" ten times reaches -100%, because increases sum. **The drawback joins at the 2-piece threshold**, the same point as the set's first bonus, so one piece of a set does nothing and costs nothing and the second turns both on together.

  

**A bonus at a higher threshold adds to the ones below it.** Ten pieces of a set hold its 2-piece, 6-piece and 10-piece bonuses together, rather than the 10-piece bonus alone. No design text said either way until 2026-09-11, when this was chosen as a labelled judgement: Diablo III writes its 6-piece bonuses to work with what its lower ones grant, and maxroll's Last Epoch guide says a set's further bonuses need more pieces worn rather than replacing the earlier ones.

  

**Where the counting happens.** `UCataclysmItemModifiers::AccumulateEnchantmentsInto` counts the worn items carrying each set, grants every row of that set whose threshold the count reaches, and grants the set's drawback once. An item is one piece of a set however many of its enchantment slots carry that set, and an item carrying two different sets is a piece of each. A set with no drawback row written grants nothing at all, which is the same rule the drop follows when it declines to offer one.

  

**All fourteen sets do something.** Each of their 42 bonuses (2, 6 and 10 pieces) and 14 drawbacks has at least one row in `game/Data/EnchantmentEffects.csv`, counted on 2026-12-30.

  

**A player builds a set out of their own gear rather than finding fixed set
pieces.** The project owner ruled this on 2026-09-08: "It's like giving the
player the ability to build a custom set piece instead of having it be a specific
item. It's different than most other set items in the genre, but it prevents them
from being blatantly overpowered like in d3, or completely useless like in last
epoch." Diablo II, Diablo III and Last Epoch all make a set an item identity
instead, so this declines the one shape every shipped game in the genre uses.
`docs/DECISIONS.md` records the ruling and that the departure is deliberate.

  

**This section used to describe the opposite and it was never built.** It said a
set item was "a Legendary and above item that belongs to a named set", that a
named set was the only itemisation layer buying bespoke geometry, and that no set
was enumerated yet. All three were wrong by 2026-09-08. Fourteen named sets are
written, and the 55 rows they had then — 42 positives and 13 negatives — could not
appear in the game at all, because the draw refused every set row and the
mechanism that was supposed to hand a set out whole was never written. There are
56 set rows now: the fourteenth drawback was written on 2026-09-08.

  

**A set needs no models of its own.** Rarity does not change an item's model and
neither does a set: a set piece is an ordinary item carrying a set enchantment.
That is what removes the art cost the old wording counted, which at fourteen sets
with a 10-piece bonus each would have been at least 140 models.

  

**Fourteen sets are written**, numbered 5 to 18 in the enchantment sheet's set
columns (issue #1443).
They are Archon's Aegis, Tyrant's Chains, Chronomancer's Time-Lock, Mana Weaver,
Brute's Heart, Spellblade's Will, Demon King's Regalia, Plague Doctor, Starvation,
Null Emperor, Shard of Anarchy, Divine Retribution, Warlord's Will and Reaper's
Embrace. Each has three positive rows, one per threshold, and the one negative row
a set needs. **All fourteen are complete**; Shard of Anarchy's drawback was the
last written, on 2026-09-08. A set missing either half is left out of the draw
rather than offered as a bonus with no cost.

  

**Shard of Anarchy's drawback picks the resistance at random**, not by rotating
through the eight in order. The owner chose random on 2026-09-08. It suits a set
whose other three effects are all randomness on a clock. **A consequence worth
knowing: random does not guarantee a cycle**, so the same resistance can be chosen
twice running and a given resistance is not down exactly one interval in eight.

  

**How often a set is drawn.** A set is one more option in the weight 1 band
rather than a fifth band beside the four. The owner ruled that sets "should all
probably be in the same bucket as t1 enchantments as they're pretty strong", and
putting them inside that band is what keeps the four shares in the weight table
above exactly true. So the band still takes 1.2% of draws, now shared. Measured
for a chest on 2026-09-08: 11 ordinary weight 1 rows against 14 offered sets,
giving all sets together about 0.66% of draws and one named set about 0.047%. The
ordinary count is per slot — twelve weight 1 positives are written and one of them
is weapon-only, so a chest sees eleven and a weapon twelve.

  

**What is not built yet.** Since 2026-09-11 an enchantment outside a set changes a
character's stats when the Enchantment Effects sheet of the design workbook states
what it grants, but a set row grants nothing yet, so none of the rules above is
implemented.
They are recorded so that whoever builds enchantment effects does not have to
re-derive them. That work is the rest of issue #45, and so is counting how many
equipped items carry a set, which is what turns a threshold on.

  

**This paragraph used to say the drawback rule was undecided**, and it was
until the owner settled it on 2026-09-08. The ruling is stated above. It was left
standing here for a few hours after `docs/DECISIONS.md` had already recorded the
answer, so the document said both things at once; that is why the sentence naming
it as open is called out rather than quietly deleted.

  

## **Gear Leveling**

Gear can be upgraded from +1 to +10 using upgrade stones obtained as dungeon drops. Two +1 stones combine into a +2, and so on. Upgrades are sequential — you cannot skip levels. The max upgrade stone tier that can drop is capped by the current difficulty tier.

**Each upgrade consumes two stones of the level the item goes to**: two +3 stones raise a piece from +2 to +3. That is the forge's operations row ("Consumes two upgrade stones"), the materials paragraph ("a +8 stone is what raises a piece to +8, and two of them are consumed") and the design workbook ("Uses two +x upgrade stones"). **This table counted one stone per level until 2026-11-19** -- 1, 3, 7 and so on to 1,023 -- against those three; the coordinating session ruled that the three outvote it, since the table is arithmetic from them, and the counts below are two per level with two stones of a level combining into one of the next: to reach +N takes 2^(N+1) − 2 +1 stones in all.

| Upgrade Level | +1 Stones Required (cumulative) |
| :-: | :-: |
| +1 | 2 |
| +2 | 6 |
| +3 | 14 |
| +4 | 30 |
| +5 | 62 |
| +6 | 126 |
| +7 | 254 |
| +8 | 510 |
| +9 | 1,022 |
| +10 | 2,046 |

**Where it is done.** At the Cataclysmic Forge, in the capital, between walks (section VII). Until the capital's Smith exists, the forge's screen opens from the empire map's "Forge" button, under the empire upgrade tree's; it opens during a walk too, to be read, and refuses every craft there. Ruled 2026-11-19.

**Each level's upgrade takes days equal to the level it reaches**, plus the time penalty below: raising a piece from +0 to +10 takes 55 base days. The owner's ruling of 2026-11-21, word for word: "+0 to +10 takes 55 days per item (1+2+...+10)", reading the workbook's "1 day per tier. (Max of 10)". Until then one day a level was built (issue #2830).

**Every craft's days are forge days, and the run spends a fifth of them, rounded, and at least one.** The owner's ruling of 2026-12-20, word for word: "We should lower the amount of days forge actions cost." A part of a day was then put to the owner and rejected: "you can't increment the days run by less than a whole number value... 8.3 days means nothing, that's just 8 days". The owner then chose, from a list: "20% of today, min 1 (Recommended)". A craft's forge days are counted as before (its base days, the residue's time penalty, the Tainted Shards, then the empire tree's crafting nodes); the days of the run it takes are those times 0.2, rounded half up, and at least one; a craft of none takes none. Its gold is still priced from its base days. A craft of 1 to 7 forge days takes one day of the run, 8 to 12 take two, and 13 to 17 three. The owner's tier 2 run made 75 forge actions costing 412 days, against walks of 21.5 to 34.2 days; the same 75 under this rule cost 93.

**Every craft costs gold**, issue #2830, after the owner's answer of 2026-11-21: "I have costs set in the crafting excel sheet. Something like that should be implemented". The sheet gives the multiplier, `(CR / 50) + 1`, and no base price, so the base was set by the coordinating session under the owner's delegation of numbers: **250 gold for each base day of the craft at difficulty tier 1**, one day's price for a craft of none, times the tier's gold scale (1, 3, 6, 10, 14, 19, 24, 30), times the multiplier, rounded to whole gold. The 250 is a judgement: about a third of one walk day's gold by the only estimate there is (7,000 to 14,000 gold for a 12-floor tier 1 walk, #2742; nothing measured). A craft without its gold is refused and nothing moves.

**Combining two stones into one of the next level costs gold and no day, and adds no residue**, because it changes no item; the operations table has no row for it. The no-day judgement is of 2026-11-19 against "All capital services cost time", recorded in `docs/DECISIONS.md`; the gold is the owner's answer of 2026-11-21, "Gold only (Recommended)": **50 gold at the lowest rung (a +1 stone), doubled for each rung above it**, times the tier's gold scale, for stones and gems alike. Climbing one gem from Everyday to Ascendant takes 63 combines and 9,600 gold at tier 1.

  

## **Sockets and Gems**

Gear has sockets that accept gems. Gems provide stat bonuses and have the same rarity tiers as gear. Gems are upgraded by combining lower-tier gems. The total socket count across all equipment is 45.

  

**How gems work, ruled by the coordinating session on 2026-11-21 (issue #46)** from this document, each gem's own text and the owner's precedent for attributes. `docs/DECISIONS.md` has the entry and the research.

  - **What a gem gives.** A gem that applies an ailment is a flat chance on that ailment, as the ailment affixes are. Every other gem is an increase, as its text says ("Increases ..."). The Gems sheet states a fraction and the stat pipeline percentage points, so Of The Viper's Everyday 0.2 is +20 poison chance and Of Life's Cataclysmic 0.85 is 85% increased maximum health. Each gem's stat and bucket are the Gems sheet's Stat and ValueKind columns.
  - **Four gems raise a stat no class has a base for**: Of The Bulwark (block chance), Of The Wraith (evasion), Of Urgency (cooldown reduction) and Of The Goblin (magic find). They stay as they are, and a gem's tooltip says plainly when it does nothing for the character, as the owner ruled for attributes ("Keep it, just explain it").
  - **One effect per gem**, whatever it is socketed into, and **a two-handed weapon does not double its gems**: its 6 sockets already equal a pair's 3 + 3.
  - **Sockets are typed.** Each socket is Attack, Defense or Utility, rolled evenly on a drop, and a gem fits a socket of its own type. Change Socket Type lets the player choose the new type. "Sockets on this equipment fit any gem type" lifts the restriction for that piece.
  - **The two gem enchantments act on their own piece only**, ruled by the coordinating session on 2026-11-22 (issue #46). "Sockets on this equipment fit any gem type" is read off the piece whenever a gem is socketed or applied, and never changes a socket's own type; a gem it let in stays socketed and stops acting while the piece no longer carries it, until the piece carries it again or the gem is unsocketed (a judgement). "Gems in this equipment are 50% less effective" halves the value of each gem in that piece, before it is added, and nothing else, as Path of Exile's "increased Effect of Socketed Abyss Jewels" scales the jewels in one item; it is not rounded.
  - **Socketing and unsocketing are crafts at the Forge**, between walks, at the costs in section VII: Socket Gem uses a Jeweler's Setting Agent, and Unsocket Gem uses Dismantling Dust and returns the gem. There is no free removal.
  - **Gems stack**, one stack per gem and rarity, in the inventory and the stash, for the reason crafting materials stack.
  - **Two gems of one kind and rarity combine into one of the next rarity**, with no day and no residue, as two upgrade stones combine, for the gold a stone combine of the same rung costs: 50 gold for two Everyday gems, doubled for each rarity above (issue #2830). There is no limit by difficulty tier (the owner, 2026-11-21: "I don't think I want to cap what players can level their stuff to").
  - **A gem in a potion slot gives its stat for the 3 seconds the potion's heal runs.** That is a judgement, to be looked at again before it is built.
  - **How often gems drop is measured in the simulation, and falls with the difficulty tier.** A kill drops gems on a roll of its own, at the Enemy Drops sheet's Gem Drops column: 0.0140 gems for every gear drop at tier 8, the least that lets a full clear of tier 8's dungeons fill tier 8's reference character, rounded up (`sim/analyse_gem_drops.py`). It was 0.0136 from 2026-11-24 (0.0068 of the gear column before it halved) until 2026-12-02, when Boss-rung creatures stopped being rolled (issue #3047) and the need rose to 0.013917; the coordinating session ruled the rule applied again. **Each tier below 8 drops three quarters of the tier above's gems**: 13%, 18%, 24%, 32%, 42%, 56%, 75% and 100% of tier 8's rate at tiers 1 to 8, so tier 1 dropped about one gem an Outpost dungeon and five or six in an average 50-floor dungeon when that was ruled; the short dungeons of 2027-01-01 hold fewer floors, and each kill drops a third more. The project owner ruled on 2026-11-24 (issue #2853), choosing "Milder: tier 1 gets 1/8 (Recommended)": the rate scales by tier, less steeply than halving per tier, tier 1 getting about an eighth and tier 8 keeping its rate. Until then every tier dropped tier 8's rate, and a fresh character held seven gems after one Outpost dungeon, more than tier 1's whole reference character. Three quarters a step is a judgement: one plain step at every tier, and every tier still drops more than a full clear of it needs to fill its reference character, from 1.01 times at tier 8 to 41 times at tier 1.

  

**The table below is a MAXIMUM, and an item drops with anywhere from none of them up to all of them.** A Chest can drop with no sockets or with six, and neither is more likely than the other; the difficulty tier does not gate it, which makes this the one part of a drop that does not rise with depth. `docs/DECISIONS.md` records the decision and the two alternatives that were declined.

  

**That is what the Add Socket craft is for.** It uses a Shattered Core at 15 residue and three days, and it only has something to do because drops arrive below their maximum. Reaching the 45 sockets the reference character in section IV carries therefore takes crafting, which is why that character is described as the ceiling of a tier rather than a requirement.

  

| Slot | Sockets | Notes |
| :-: | :-: | :-: |
| Helmet | 2 |   |
| Chest | 6 | Most sockets of any armor piece |
| Shoulders | 2 |   |
| Gloves | 2 |   |
| Pants | 4 |   |
| Boots | 2 |   |
| Belt | 4 |   |
| Rings (x8) | 1 each | 8 total |
| Necklace | 1 |   |
| Relic | 4 |   |
| 1H Weapons | 3 | Two of these give 6, matching a 2H weapon |
| 2H Weapons | 6 |   |
| Potion slots | 1 each | Gem potions, 4 slots |

  

# **VII. Crafting — The Cataclysmic Forge**

The Cataclysmic Forge is a high-stakes, deterministic crafting system built around the game's core theme of Time Management. A craft never destroys the item being crafted. The Forge's primary penalty is a strategic setback — crafting expensive items costs the player valuable days needed to manage the Empire and defend against the next Surge.

**The Forge cannot cost a player anything permanent.** Its worst outcome is that residue accumulated across worn equipment reaches a threshold at which the character is hunted by a corrupted copy of itself, and losing that fight ends the run. Ending a run costs the run, not the character, which is stated in full under Ending a Run in section II. That worst outcome is described under Worn Residue and Consumption below. It is warned before it can happen, and it is avoidable by managing residue.

  

## **Cataclysmic Residue (CR)**

**An item carries Cataclysmic Residue (CR) from the moment it drops, and every modification made to it adds more.** This residue represents the instability and corruption inherent in powerful gear and in forcefully modifying it. As CR increases, crafting becomes exponentially more expensive and time-consuming.

  

**How much a drop carries is decided by its rarity, and it is a band rather than a figure**, so two pieces of the same rarity differ. The bands are the Residue On Drop Lowest and Residue On Drop Highest columns of the Gear Rarity sheet in `docs/All_Things_Cataclysm.xlsx`. A Cataclysmic drop carries **300 to 500**, and the rest of the ladder is that band scaled by the rarity's position, down to 38 to 62 on an Everyday piece.

  

**The bands of neighbouring rarities overlap on purpose.** A lucky Superb piece arrives cheaper to improve than an unlucky Masterful one, so residue is a trade rather than a strict second ladder running beside rarity.

  

**What that costs, by this section's own two formulas.** A freshly dropped Cataclysmic piece costs seven to eleven times the gold to craft and three to five real in-game days per craft, before it has been modified at all. Every rarity above Quality arrives past the 100 at which the critical time penalty begins. That is heavy on purpose.

  

**A better item is therefore more expensive to improve, and brings its wearer nearer the Consumption Threshold.** That is the trade this makes: residue is a cost throughout and never a benefit, so a Cataclysmic drop is not simply better than a Masterful one. `docs/DECISIONS.md` records the decision, which the project owner made on 2026-08-18 and which reversed what this section previously said.

  

**What decides whether all this is dangerous is the Consumption Threshold, and it is worked out from these bands rather than judged against them.** There is one per difficulty tier, listed under Worn Residue and Consumption in section VII. It is 1.1 times a full set of the best rarity the tier drops, so a character can wear the best its tier drops as it drops, and what it crafts on that set is what brings it to the threshold. Because the threshold follows these bands, changing a band moves it, and nothing has to be retuned by hand but the last three tiers.

  

| CR Range | Effect |
| :-: | :-: |
| 0 - 99 | Cost penalty (gold multiplier increases). Time penalty minimal. |
| 100+ | Critical Time Penalty kicks in — crafting costs real in-game days. |

  

**The penalty is one global rule, not a property of any material.** Two formulas
apply to every craft, whatever material it uses:

  - **Gold cost multiplier: `(CR / 50) + 1`**
  - **Craft time penalty in days: `CR / 100`, rounded down**

  

The residue used is the item's own residue at the moment the craft begins, before
the craft's own CR is added.

  

| Item's current CR | Gold cost multiplier | Craft time penalty |
| :-: | :-: | :-: |
| 0 (new item) | 1x | +0 days |
| 50 | 2x | +0 days |
| 99 (maximum before the time penalty) | 3x | +0 days |
| **100 (the break point)** | 3x | **+1 day** |
| 200 | 5x | +2 days |
| 500 | 11x | +5 days |

  

Both formulas reproduce every row of that table. The 99 row is `(99/50)+1 = 2.98`,
shown rounded; every other row is exact. **The multiplier is not rounded in the
calculation**, ruled by the coordinating session on 2026-11-21 (issue #2830): at CR 10
it is 1.2, and only the final gold figure is rounded, to whole gold.

  

## **What a Player Can Do at the Forge**

Twenty operations, and Combine. Each names the material it consumes, if any, the residue it adds to
the item, and its base craft time in days before the CR time penalty above is
applied. Every day in the table is a forge day: the run spends a fifth of a craft's forge days, rounded, and at least one (above).

  

| Action | Material | CR added | Base days | Note |
| :-- | :-- | :-: | :-: | :-- |
| Reroll Affix Value | Corrupted Mote | 2 | 0 | Low-risk, high-frequency action |
| Unsocket Gem | Dismantling Dust | 3 | 1 | |
| Imprint Enchantment | Aetherial Shard | 5 | 2 | Adds one enchantment in a slot of its own, drawn at random as a drop draws one, and gives up nothing (ruled 2026-12-09; until then it gave up the regular affix the player chose). Only a piece with four affixes and fewer than four enchantments, Masterful and up, at the gear level the rarity it becomes needs (issue #47) |
| Socket Gem | Jeweler's Setting Agent | 5 | 1 | |
| Deterministic Affix | Schematic Fragments | 5 | 1 | Adds an affix the player chooses, always at tier 1, from the affixes the player has learned (issue #2919; tier 1 ruled 2026-12-16). A hybrid is added at tier 3, for the residue, days, gold and Potency Crystals of the two raises as well: 35 CR, 6 days, 750 base gold and two crystals (issue #2915). Built by crafting slice 3; before it the forge offered every affix at T1 to T7, priced 5 CR and 1 day per tier, at most 8 days, and a flat 250 base gold |
| Change Socket Type | Focusing Lens | 10 | 2 | |
| Infuse Random Damage Type | Elemental Cinder | 10 | 1 | |
| Upgrade Affix Tier | Potency Crystal | 10 × current affix tier | The tier reached | Raises an affix by one tier, never past the tier learned for that affix, and at most 7. A dropped affix above its learned tier keeps its tier and cannot be raised until that tier is learned (ruled 2026-12-16). Built by crafting slice 3; before it the forge charged the current tier's days and had no learned cap |
| Chosen Enchantment | Aetherial Shard | 10 | 4 | Adds the enchantment the player chooses, from those learned by dismantling, with a drawback drawn as a drop draws it. The same pieces as Imprint Enchantment. 1,000 base gold, its 4 days at the sheet's 250 a day. A judgement to tune (issue #2919, crafting slice 4) |
| Change Base | None | 10 | 2 | Turns a piece into another base of its slot, a weapon into another base of its weapon type. Everything else on the piece is kept. 500 base gold, its 2 days at the sheet's 250 a day (the owner, 2026-12-30; below) |
| Affix Shifting | Crystal of Instability | 15 | 1 | Rerolls the stat type, not its value. Cannot be used on enchantments. An affix below tier 3 never becomes a hybrid, which starts there (issue #2915) |
| Add Socket | Shattered Core | 15 | 3 | |
| Change Damage Type | Prismatic Catalyst | 20 | 0 | |
| Upgrade Item Level | Upgrade Stone | 25 per tier | 1 per tier, maximum 10 | Consumes two upgrade stones |
| Perfect Roll Attempt | Primal Spark | 50 | 5 | Forces the maximum stat roll |
| Infuse Specific Damage Type | Sovereign Ingot | 50 | 5 | |
| Change Enchantment Negative | Regret Essence | 100 | 7 | Draws a different drawback at random, never milder than its benefit, with a new number; the benefit and its number are kept. A set's drawback is not changed (issue #47) |
| Accelerate Craft | Tainted Shard | 0 | −1 | Removes one day of the run per shard, after the fifth, never below one day; only on a craft whose residue carries a penalty day (2026-12-20) |
| Reduce CR Gain | Chaos Stabilizer | −50% of the CR of the craft it is used with | 0 | Chosen on a craft's own press, and spent by that craft |
| CR Cleanse | Purified Essence | −50% of accumulated CR | 1 per 500 CR removed | The resource-heavy safety valve |
| Combine | None: the two combined | 0 | 0 | Two stones of a level, or two gems of a kind and rarity, make one of the next; gold only, 50 at the lowest rung and doubled for each rung above (issue #2830) |

  

**The three rows above Combine are the tools that manage residue rather than add it**, and they
are what makes the Consumption Threshold below avoidable. Accelerate Craft buys
back time, Chaos Stabilizer halves what the craft it is used with costs in residue, and
Purified Essence halves what has already accumulated.

**A Tainted Shard removes one day of the run, and never takes a craft below one day.** The coordinating session's ruling of 2026-12-20, under the rule that a mechanic has no exception a player must find by testing: once a craft's forge days became a fifth of themselves, a shard that removed a forge day usually changed nothing, and was spent for nothing. So the shard acts last, on the days of the run, and only a craft whose residue carries a penalty day may take one, as before. A craft at one day of the run refuses it and says it is already at the fewest; more shards than the craft's days above one are refused. In practice a shard turns a craft of two days into one.

  

**Dismantling a carried piece is not an operation of the table: it destroys the piece and adds nothing.** It is the stated source of Schematic Fragments and Dismantling Dust, at the Forge, instantly: no gold, no days, no residue and no material, by the owner's "No days" asked of selling and dismantling (issue #2848). A dismantle gives:

- the socketed gems, back to the bag;
- one upgrade stone of each level the piece was raised through, half of the two each level consumed. A piece records the gear level it arrived at, so a Legendary that dropped at +4 refunds nothing for those levels;
- Schematic Fragments by rarity: 0.06 for Everyday to Masterful, then 0.1, 0.2, 0.4 and 0.8;
- Dismantling Dust, 0.02 for each socket;
- base upgrade stones by rarity, by the owner's wish that shattering drops should help farm stones: 0.025 to Masterful, then 0.05, 0.1, 0.2 and 0.4. Each is a material tier's stone, rolled as a material drop rolls one with the player's magic find, and held at the best stone the piece's own tier can drop.

Each fractional yield gives its whole part and one more with the fraction's chance, drawn from the run's seed and the day. Salvage Protocol (2.5% a point) and Disassembly Expert (20% on Masterful and above, the owner's text of 2026-12-17) raise the drawn yields and never the refund. A worn piece and the weapon made at creation are not dismantled.

  

**Change Base turns a piece into another base of its kind, and keeps everything else.** The owner, 2026-12-30, "Yes, all three", to the page of 126 bases whose third question was whether the forge should do this for days and gold, with the random stats kept. `docs/DECISIONS.md` has the entry.

- **Which bases.** Another base of the piece's slot, and for a weapon of its weapon type: a Helm becomes a Hood, a Circlet, a Visage or a Diadem, a Greatsword a Claymore, and never a Sword. The base the piece has cannot be chosen.
- **What changes.** The base, so the piece's name and its built-in stats, read at the piece's own upgrade level. A +10 Greatsword's 155 attack damage becomes a +10 Claymore's 135 with 15% increased area of effect.
- **What is kept.** The rarity, every affix with its tier and roll, the enchantments and so a set piece's set, the sockets and gems, the damage types, the upgrade level, the residue it had, and its place: a piece worn while it changes is worn on, and a carried one stays in its cell.
- **What it costs.** No material. 10 residue, 2 forge days and 500 base gold, so one day of the run and 500 gold on a piece with no residue at tier 1. The residue's gold and days, the tier's gold, a Chaos Stabilizer, Tainted Shards and the empire tree's forge nodes act on it as on every other craft, and a day it takes can end a dungeon's time.
- **What it refuses.** A base of another slot or weapon type, the base the piece has, and too little gold. A worn piece whose change would cross the Consumption Threshold asks first, as every craft does.
- **On the screen.** The Forge tab's last group, CHANGE BASE, lists every base the chosen piece can become at once: the line "Base now: Helm: +80 to armor", then each other base with its price and days, and under it its built-in stats at this piece's level beside today's, as "+2% to evasion, new; loses +80 to armor" or "+54 to attack damage, down 8". One press chooses a base and the confirm button makes it. With too little gold, one line under the heading says so and the bases are greyed with their price.

  

**Ordering the table by CR is deliberate.** The cheapest operations are the ones a
player repeats — rerolling a value costs 2 — and the ones that change what an item
fundamentally is cost an order of magnitude more. Changing an enchantment's
negative effect is the most expensive single action in the game at 100 CR, which
by itself takes a new item to the break point where days start being charged.

  

## **Learning Recipes by Dismantling**

**Crafting a chosen affix or enchantment needs it learned first, and dismantling is how it is learned.** The owner's ruling of 2026-11-25 (issue #2919), with the rulings of 2026-12-16 and 2026-12-17 below. It replaces this document's earlier "any affix, any tier". None of it is built yet; crafting slices 3 and 4 build it.

- **Dismantling teaches every affix on the piece**, dropped or crafted alike, since a player cannot tell them apart: the affix's known tier becomes max(known tier + 1, the affix's tier on the piece), at most 7. An affix never dismantled is unknown.
- **Dismantling teaches every enchantment on the piece**, identified by its benefit row. Set enchantments are learned like any other since 2026-12-30: the owner, 2026-12-27, "Finding useful set pieces this way would be nearly impossible and infuriating". One is imprinted with its set's own drawback, as a drop has it. Skill enchantments are learned too.
- **What is learned is kept per lethality mode, beside gold**, and a Solo Self-Found character keeps its own (owner, 2026-12-16: "Per mode, like gold"). Saves from before learning start with nothing learned (owner: "Start empty").
- **Tiers are crafted in order** (owner, 2026-12-16): the chosen-affix craft adds at tier 1, and Raise Tier moves one tier at a time, never past the tier learned for that affix. A hybrid starts at tier 3, so it is added there for the price of all three steps (issue #2915). A dropped affix above its learned tier keeps its tier and cannot be raised until that tier is learned.
- **A craft takes days equal to the tier it reaches**: adding an affix takes 1 day and raising to tier N takes N days, so one affix from nothing to T7 takes 28 base days, the same shape as the item level's 1 + 2 + ... + 10 = 55. The empire tree's Industrial Speed, Sovereign's Assembly, Master Craftsman and Ancient Techniques lower it, and every craft still takes at least one day (`docs/DECISIONS.md`, 2026-12-17, has the table). Since 2026-12-20 these are forge days, and the run spends a fifth of them, rounded, and at least one.
- **The chosen-enchantment craft**, at the Enchanter, offers learned enchantments only: one Aetherial Shard, 10 CR, 4 base forge days (one day of the run) and 1,000 base gold (the sheet's 250 a day), a judgement to tune. The benefit is chosen and the drawback is drawn as a drop draws it; a set's enchantment brings its set's own. The random Imprint stays, drawing from every enchantment. **The enchantment is chosen from one list of the learned ones that fit the piece**, with a search field and a button for each kind (all, general, one skill, aura, set), and one click chooses (the owner, 2026-12-27: "Right now you have to click through the entire list to find the one you want and that's terrible"). The search finds every enchantment whose text or whose skill's name or tags hold all the words typed.
- **Two empire tree nodes act on learning, by the owner's text of 2026-12-17.** Apprentice Smith raises a random affix one tier after a craft, and "if you don't know the next tier, this trigger learns it for you". Rough Draft gives a crafted item a chance of a fifth affix, at the best tier a drop can roll for the run (difficulty tier + 1, at most 7, and a hybrid at 3 at the least, as built), which "cannot be modified" by any craft. The fifth affix has a slot of its own beside the four, so any crafted piece can gain it however many of the four are filled, it does not change the rarity, and no craft reaches it; it counts for the stats, the price and dismantling like any other (empire tree slices 6 and 7, the coordinating session's rulings of 2026-12-17). Imprint treats a piece with that fifth affix as it treats one with four: "Imprint does the same thing with a 5 affix item as it does with 4" (the owner, 2026-12-17). The merchant pays for the fifth affix like any other, 100 gold a tier (the owner confirmed, 2026-12-17).
- **Exalted items, by the owner's texts of 2026-12-17.** Flawless Production gives a crafted item a chance to "become Exalted (all rolls to +50 of their max values)", and Residue Mastery adds to that chance for every 500 residue worn, at most 20%. An Exalted piece reads every affix, its fifth included, at its tier's maximum times 1.5, whatever the roll (the owner chose "50% above max"). It is one mark on the piece, not one per affix, so an affix added later is Exalted too. Rerolling or perfecting an affix on an Exalted piece would change nothing, so both are refused; raising a tier is not (the coordinating session's rulings of 2026-12-17).
- **A Learned tab lists what is known**: affixes by item slot with their known tier, then enchantments; an unlearned entry is listed greyed out with "dismantle a piece that has it". The play-loop log names what each dismantle taught.

**Where it is done: one crafting screen with five tabs**, Forge, Enchanter, Jeweler, Dismantle and Learned, each laid out as an item list, the item's card, and grouped action rows that show the material held, the gold and the days, with a before-and-after preview and one confirm button named for the action. The owner approved mock images of the five tabs on 2026-12-16. Each tab becomes its Capital Service's screen when the walkable capital is built.

**Built in crafting slice 1 (2026-12-17):** the forge's screen has the Forge, Enchanter, Jeweler and Dismantle tabs, in the three columns, with the preview and Cancel and confirm buttons under the actions; Learned comes with learning in crafting slice 2. A tab only chooses which actions are shown, and every action works as it did before tabs. The Forge holds the item's level, its affixes and the residue tools; the Enchanter its enchantments and, a judgement since no mock placed them, a weapon's damage types; the Jeweler its sockets and every combine, stones and gems; the Dismantle tab the dismantle. **The confirm button is the second press, and before it is pressed its words name the action and the gold and days the craft will charge**; the first press still asks, and pressing a row twice still works. **A family with nothing to offer shows its heading and the reason, greyed**, never an empty column (the coordinating session's rulings of 2026-12-17). **Not yet built:** a row's own material, gold and days columns; until then the preview and the confirm button say them.

**Built as styled screens, from crafting screen slice 1 (2026-12-17):** the owner, after seeing the working but plain screen: "I want the crafting screens to look like the mock ups ... I want these ones to be built the correct fancy way so they look good." So the crafting screen is a styled Widget Blueprint, `WBP_CraftingScreen`, built to match the five approved mocks, and its tabs are `WBP_CraftTab`s. A script, `tools/generate_crafting_screen_assets.py`, writes their layout and style from the mocks' numbers (`tools/crafting_screen_spec.py`) and rebuilds them on every run; this is an exception for the crafting screens only, recorded in `docs/DECISIONS.md`. Slice 1 builds the opaque panel and its frame, the title, the five tabs with the shown one underlined, the gold held, and the three columns with their rules, the card's frame, the preview's rule and the styled Cancel and confirm buttons. Learned is the fifth tab, shown empty with its reason until the screen lists what has been learned; dismantling teaches affixes since crafting slice 3, so the reason says that. The rows are still plain buttons until slices 2 and 3 give the pieces, the card's lines and the actions their own styled rows with the material, gold and days columns. Every slice ends with its captures set beside the mocks (`tools/compare_crafting_mocks.py`) and every difference listed.

**Crafting and the merchant.** The merchant pays 100 gold for each affix tier, 500 for each enchantment and 200 for each upgrade level (owner, 2026-12-17). Once the chosen-affix craft adds at tier 1, it cannot make gold at the merchant: at difficulty tier 1, no residue and no forge nodes it costs 250 gold and adds 100 to the price, and a hybrid, added at tier 3, costs 750 and adds 300. Until crafting slice 3 the built forge adds a chosen affix at up to T7 for the same 250 gold, which sells for 50 to 450 gold more at tiers 3 to 7.

  

## **Crafting Materials**

Twenty-seven materials. Tier is the rarity band it drops in, not an item level.

  

**The ten upgrade stones are one material family spread across all five rarity bands**, two to a band, decided by the project owner on 2026-08-23. A stone is named for the level it takes an item to, so a +8 stone is what raises a piece to +8, and two of them are consumed. See Gear Leveling in section VI for how they combine.

**Why they are not all one band.** A material drop picks evenly among the materials sharing its rarity band, so ten stones in one band would make ten of that band's thirteen materials upgrade stones and crowd out everything else in it. Spreading them also makes a stone's rarity track how far into a piece's life it is used: a +1 stone is Common and a +10 stone is Extremely Rare, so finishing a piece is a long errand rather than a purchase.

  

| Material | Tier | Source | What it does |
| :-- | :-: | :-- | :-- |
| Corrupted Mote | 1 (Common) | | Affix reroll currency |
| Dismantling Dust | 1 (Common) | Dismantling items with sockets | Safe unsocketing |
| Schematic Fragments | 1 (Common) | Dismantling items | Deterministic crafting |
| Upgrade Stone +1 | 1 (Common) | | Raises an item to +1 |
| Upgrade Stone +2 | 1 (Common) | | Raises an item to +2 |
| Jeweler's Setting Agent | 1 (Common) | | Sockets a gem |
| Tainted Shard | 2 (Uncommon) | | Removes one day of crafting time |
| Upgrade Stone +3 | 2 (Uncommon) | | Raises an item to +3 |
| Upgrade Stone +4 | 2 (Uncommon) | | Raises an item to +4 |
| Elemental Cinder | 2 (Uncommon) | | Adds a random damage type to a weapon |
| Potency Crystal | 2 (Uncommon) | | Raises an affix to the next tier, to a maximum of 7 |
| Aetherial Shard | 3 (Rare) | Dungeon bosses and elites | Imprinting catalyst |
| Chaos Stabilizer | 3 (Rare) | Dungeon bosses and elites | Halves the CR gain of the craft it is used with |
| Shattered Core | 3 (Rare) | | Adds a socket |
| Prismatic Catalyst | 3 (Rare) | | Changes a weapon's damage type |
| Upgrade Stone +5 | 3 (Rare) | | Raises an item to +5 |
| Upgrade Stone +6 | 3 (Rare) | | Raises an item to +6 |
| Crystal of Instability | 4 (Very Rare) | | Affix shifting |
| Focusing Lens | 4 (Very Rare) | | Changes a socket's type |
| Sovereign Ingot | 4 (Very Rare) | | Adds a specific damage type to a weapon |
| Upgrade Stone +7 | 4 (Very Rare) | | Raises an item to +7 |
| Upgrade Stone +8 | 4 (Very Rare) | | Raises an item to +8 |
| Upgrade Stone +9 | 5 (Extremely Rare) | | Raises an item to +9 |
| Upgrade Stone +10 | 5 (Extremely Rare) | | Raises an item to +10, the maximum |
| Regret Essence | 5 (Extremely Rare) | | Changes an enchantment's negative effect |
| Purified Essence | 5 (Extremely Rare) | | Halves accumulated CR |
| Primal Spark | 5 (Extremely Rare) | | Forces a maximum stat roll |

  

**Seven of them have no stated source.** Where a material drops is not
designed yet for those, and the loot tables that would answer it do not exist.
That is issue #531, and it does not block the operations above. The ten upgrade
stones are not among the seven: they drop in their rarity band like any other
material.

  

## **Worn Residue and Consumption**

Cataclysmic Residue is a property of an item. **Worn Residue** is the sum of the residue on every item the character currently has equipped. It is a property of the character, it changes whenever equipment changes, and it is shown on the character sheet at all times.

  

Worn Residue grants nothing. It is not a resource and it does not make the character stronger. Residue is a cost throughout -- including the residue an item arrives with, described in section VI -- and it becomes dangerous only if the player ignores the tools that manage it: Purified Essence, which halves accumulated residue, and the Residue Protocols node on the Empire tree, which ignores 5% of residue per point.

  

**The Consumption Threshold, one per difficulty tier.** If equipping an item would take Worn Residue to or past the threshold for the tier being played, the game states the resulting total and the consequence, and asks the player to confirm before the equip happens. There is no path across the threshold that does not show the warning first. Crossing it is always a decision the player made on purpose.

  

| Difficulty tier | Consumption Threshold | Best rarity the tier drops | Worn Residue of a full set of it, as it drops |
| :-: | --: | :-: | --: |
| 1 | 4,000 | Masterful | 3,600 |
| 2 | 5,000 | Legendary | 4,500 |
| 3 | 6,000 | Mythical | 5,400 |
| 4 | 7,000 | Ascendant | 6,300 |
| 5 | 8,000 | Cataclysmic | 7,200 |
| 6 | 8,350 | Cataclysmic | 7,200 |
| 7 | 8,700 | Cataclysmic | 7,200 |
| 8 | 9,000 | Cataclysmic | 7,200 |

  

**The rule: a full set of the best rarity the tier drops fits, with a tenth to spare.** Eighteen pieces of rarity number tier + 3, each at the middle of the band it drops with, times 1.1, rounded up to a whole hundred. The project owner, 2026-12-28: "We need to up the limits on corruption. At least in t1 and t2. Right now I can't even equip a full set of gear without already being at the limit." A fully geared tier 1 character wears all Masterful and a tier 2 character all Legendary, by the owner's ruling of 2026-12-12, so those are the sets that have to fit. **Tiers 6 to 8 are stated and not worked out**: the best rarity stops rising at tier 5, and the pieces go on being crafted, so 8,350, 8,700 and 9,000 are a judgement. The numbers are `sim/cataclysm_sim/residue.py`'s.

  

**Why one per tier rather than one number for the whole game.** The best set of tier 1 carries half the residue of tier 5's, so a single number set for the last tiers could never be reached at tier 1, and the mechanic would not exist for most of a player's first runs. This replaced "a single fixed number, to be tuned", which is what this section said until 2026-08-18.

  

**What brings a character to it is crafting.** A best set leaves 400 at tier 1 and 800 at tier 5, and every craft adds: 25 for an upgrade level, 5 a tier for an affix, 50 for a perfect roll. Lower rarities leave more: a full Superb set carries 2,700. Until 2026-12-30 the threshold assumed a character that crafts the worst drops all the way up (1,950 at tier 1, 2,400 at tier 2), and the first full set a player found was already at it.

  

**Two tools take it back.** Purified Essence halves the residue accumulated on a piece. Each point in Residue Protocols ignores 5% of the Worn Residue. Neither is a large investment, which is the point: the threshold is meant to make a player spend something, not to stop them.

  

**What crossing it does.** The character is marked. On entering the next dungeon floor, a corrupted double of the character is placed in the dungeon and hunts the player: same class, same level, same equipment, same skills. It is the same enemy described under Corrupted Stalker in section VIII, aimed at the character it was copied from.

  

**This half needs no connection.** The double is built from the player's own character, on the player's own machine. Nothing about crossing the threshold, being hunted, winning or being consumed requires a network connection or the shared table. Only the Corrupted Stalker dungeon modifier, which draws a character somebody else had consumed, needs either.

  

**In a party.** Each marked player produces one double, and every double is present for the whole party. A party of four in which three players are marked enters the next dungeon against three doubles. A player who managed their residue properly still fights their team-mates' doubles.

  

This is deliberate. Party play scales enemy health and damage with the number of players in the session, so a double copied from an over-equipped character arrives scaled for the whole party. A player who ignores residue management is not only risking their own character; they are handing the party a party-scaled copy of their own build. The consequences of that sit with the player who caused it.

  

Whether anyone is actually consumed is decided by the party rule in section VIII: if at least one player leaves the dungeon alive, nobody is consumed. Leaving alive is a reprieve rather than a solution — residue is unchanged and the doubles return on the next dungeon. Only killing the double clears residue.

  - **If the player kills the double**, residue is set to zero on every equipped item. The character keeps its equipment and the run continues.
  - **If the double kills the player**, the character is consumed. The run ends, exactly as dying in the Last Stand ends a run. The mark is taken off; the residue on the worn items stays, because only killing the double clears it. While the character is still past the threshold, the next item or craft that raises its residue asks the question again, and a yes marks it again; the empire map says so after the loss.

  

**Once, for a save from before the limits of 2026-12-30:** a character marked under the old limits whose worn residue is under today's loses the mark when it is loaded. A mark made since stays until the double is dead.

  

**What counts as killed by the double.** The double killed the player when its damage took the last of their health, however late it arrived: its own blows and skills, those of anything it commands, its damage over time even after the player has left its floor, any of its damage that the player's own items or passives turned into Bleeding or spread over time, and the player's own health debt or health costs within five seconds of the double taking health from them. A death sentence that an item gives in place of a killing blow counts for whoever dealt that blow. A death to anything else while the double hunts, a floor that drains health included, is an ordinary death, and so is one to damage left behind by a double the player has already killed.

  

**The player is warned on the screen.** Three times on every floor the double hunts: as the floor is entered, ten seconds before the double arrives, and as it arrives. The waves of a Horde dungeon in one arena count as one floor for this, as they do for the double's arrival. Each notice ends "If it kills you, the run is lost." The question asked before crossing the threshold and the floor's modifier panel say the same.

  

**Consumed does not mean destroyed.** The character survives with its levels, its equipment, its class passive trees and its empire upgrade tree, and plays the next run at the same tier, exactly as any other run ending works. What "consumed" names is that a snapshot of the character is written to the shared library of corrupted characters described in section VIII, where it joins the pool that the Corrupted Stalker dungeon modifier draws from and becomes an enemy other players fight. The character is taken into that pool; it is not taken from the player.

  

**Empire progress is kept, in every mode, including Solo Self-Found.** For an ordinary character the lethality mode's shared tree is untouched, because it never belonged to the character. A Solo Self-Found character is the only owner of its tree, and it keeps it, because it is still there to own it. The Empire-Wide Upgrades section states the general rule that no empire tree is ever destroyed.

  

**Why the run ends rather than the character being replaced mid-run.** This is the alternative the design rejected, not a description of what happens. A run is played at a fixed tier. Replacing a tier 5 character with a fresh one would leave the player at a tier they cannot survive, which is a loss presented as a continuation. Ending the run states the same penalty honestly, and it reuses a rule the game already has rather than inventing a new category of death. No character is replaced, and none is destroyed.

  

**What being consumed actually costs.** The run, and nothing else — the same price as dying in the Last Stand. This is deliberately smaller than the Consumption Threshold warning makes it sound, and the warning is still worth showing, because losing a run at a high tier is the largest setback in the game that is not permanent: the empire, the cities and every day spent building them are gone, and the next run replays the same tier.

  

# **VIII. Dungeon System**

## **Dungeon Basics**

  - Procedurally generated layouts. What a floor is spatially is under What a Floor Is below.
  - Each dungeon has: a time-to-clear estimate, a resolve timer, floor count, modifiers, and a dungeon score.
  - More floors = better rewards but more time cost.
  - **A dungeon's floors follow the ring of its city:** 3 to 5 on an Outpost, 6 to 10 on a Bulwark, 11 to 15 on a Sanctuary. The project owner, 2027-01-01: "dungeons on the layer closest to the center can get up to 15 floors, the next layer up to 10, and the next up to 5 ... and then we'd spawn more dungeons per surge to counter that." A Quest dungeon has the depth of its kind: a Rift and a Hollow 4 floors, War's siege 8, Death's horde 20 to 24 waves on an Outpost, 22 to 28 on a Bulwark and 26 to 30 on a Sanctuary, two waves to a floor. Until then an Outpost's had 5 to 10 floors, a Bulwark's 15 to 25 and a Sanctuary's 25 to 40.
  - Every dungeon has a boss on the final floor. **A dungeon cut to one floor has its boss on that floor**, a Horde dungeon's one wave and a lair of the Cursed Abomination included (the project owner, 2026-12-27: "If you reduce the number of floors in a dungeon to 1, they stop spawning bosses. Even the abomination quests.").
  - If a dungeon resolves undefeated, its listed consequence occurs (usually city damage or population loss). An ordinary dungeon hits its city once and then leaves the map.
  - If a city falls, it becomes a Dungeon City — a staging ground with more floors and multiple boss fights, triggering a Surge.
  - Dungeon Cities can be retaken. Floor count equals the number of dungeons that were in the city when it fell, at least 8 and at most 10 for an Outpost, 12 and 15 for a Bulwark, 16 and 20 for a Sanctuary (at least 20, 40 and 60 with no most until 2027-01-01). **It is retaken by walking it like any other dungeon:** a fallen city's box on the empire map is drawn dim and still opens its city screen, which lists its Dungeon City with a Walk button, and clearing it takes the city back. Until issue #2866 the box could not be pressed, so a fallen city could not be retaken from the map.
  - A Dungeon City holds **one boss per dungeon that was standing on the city when it fell and was absorbed by it** (a Quest dungeon moves away instead and is not counted), and **at most five**: with three times as many dungeons on the map a city can absorb more than a player can be asked to fight again. This is the one exception to "Every dungeon has a boss on the final floor" above; the final floor still carries one of them. Losing a heavily besieged city is therefore worse than losing a quiet one.
  - **A retaken city comes back with half its maximum Defense and half its maximum Population.** Its purchased upgrades survive the loss, and it can fall again -- retaking does not make a city permanently safe. The Tier 4 empire keystone that restores a reclaimed city to 75% instead of 50% is improving on this rule.
  - Dying costs 5 days (modified by difficulty setting) and respawns the player at the capital.
  - **Dying in an ordinary dungeon also resolves it at once**, however many days its resolve timer had left, and its consequence lands on its city: the dungeon's forces, emboldened by the death, attack the city while the player revives. The days above are still paid. **Dying in a Quest dungeon resolves it too, whichever Cataclysm sent it** (the project owner, 2026-12-23, verbatim: "also, dying causes the dungeon to resolve. You don't get progress points if you die"): it is exactly its timer running out. Its city takes the hit, its timer is full again, it stays or moves to a neighbouring city, and nothing the player did in it is kept, so the next walk begins on its first floor. Dying in a Dungeon City, which has no timer, costs the same days and resolves nothing: a judgement made on 2026-10-09 under the project owner's delegation, which held for Quest dungeons as well until 2026-12-23. A death in the Cataclysm's own dungeon or in the Last Stand ends the run. The rule for ordinary dungeons was ruled by the project owner on 2026-09-10; `docs/DECISIONS.md` has the reasoning for all of it.
  - Every **ordinary** dungeon defeated makes the last boss a little stronger, and **every Quest dungeon defeated takes the strength of one ordinary dungeon off it again** (the project owner, 2026-12-23), for every Cataclysm alike: it is the newest ordinary dungeon the same Cataclysm sent, or the next one it sends when there is none, so the order of clearing does not matter. See "What the player's clearing gives the bosses". What follows in this point is the rule as it was while the strength was floors: every **ordinary** dungeon defeated adds one floor to the Cataclysm boss dungeon. Quest dungeons and retaken Dungeon Cities do not: a Quest dungeon is the win condition itself, and retaking your own city is recovery rather than progress. **Pursuing the win condition therefore never makes the final fight harder**, and a player who clears the map meets a deeper boss than one who beelines the objectives. Settled with the project owner on 2026-09-06. **Those defeated before the boss dungeon opens and those defeated after it both count**, with no cap: it opens as deep as its roll plus every ordinary dungeon defeated so far, and grows by one for each defeated while it stands (ruled by the coordinating session on 2026-11-02, issue #1324).
    - **Ruled 2026-12-02 and 2026-12-04, not yet built (#3037):** with the Cataclysm dungeon made one boss arena per active Cataclysm, each ordinary dungeon defeated becomes one contribution to the boss of the Cataclysm that sent it, in place of one floor. See "The Cataclysm dungeon as boss arenas".
    - **No floors are added since 2026-12-09.** Each Cataclysm's boss dungeon is 125 floors and nothing deepens it (per-Cataclysm bosses; "What was built on 2026-12-09" under "How many Cataclysms must be finished to unlock the Cataclysm dungeon"). The ordinary dungeons defeated still count as contributions to the bosses.
  - **The Last Stand takes none of that growth.** When the Cataclysm reaches the capital the fight is built from its own bonuses alone — see the Last Stand section — because adding earned growth on top would punish a player twice for the same run. That fight is won once in 54 by deliberate design and the figure was chosen on purpose. Settled the same day.

  

## **What a Floor Is**

A floor is **one level of the dungeon**: a single connected space with one entrance and one stairwell down, themed by the dungeon's Cataclysm and by its type and sub-type. A floor should take an efficient player between two and five minutes, including finding the stairs. One floor costs one day of empire time to begin with, which is why a floor is a substantial space rather than a single room.

**That is a starting rate and not an invariant.** A dungeon's time-to-clear is its own property beside its floor count, and the empire upgrade tree lowers it while the floor count stays where it is. **Run time is a share of the floors, and every reduction is added to the others**: Pacing takes 1% a point, Rapid Descent 2% a point, Fleet Footed 10% and The Delver 10%, exactly half together, which is the most they can take; Imperial Roads takes 2% a point in a Dungeon City, inside the same half. The project owner, 2027-01-01: "keep the runtime ones up to however many get you to the 50% cap"; that they are shares and are added up is the coordinating session's plan, which they approved ("Yes, build it"). **Days are whole numbers**, and what a share leaves over of a day is rolled once for each dungeon: a twentieth off ten floors is 9.5 days, so half of such dungeons are walked in 9 days and the other half in 10, and the map shows which before the player goes. A point bought later can shorten a dungeon that stands already and never lengthens one. A walk is never below half the floors, rounded up, so 7 floors at half their run time take 4. Each floor costs whole days that add up to that figure, some of them none, and the clock, the map and every countdown show whole days. The project owner, 2026-12-21: "you can't have .x of a day. It's either a day or it isn't."; 2027-01-01: "days are whole numbers"; and the same day, asked "Should each dungeon roll for the leftover part of a day?": "Yes, roll it". What pays for each percent of run time removed counts the percent, before the roll. A dungeon's resolve timer is a whole number of days too. No walk is under one day, and only the empire tree's The Last Stand option goes below half, to one day in a city within 7 days of falling. A fifteen floor dungeon made quicker to walk is still fifteen floors deep, still worth what fifteen floors are worth, and its resolve timer is unchanged, because that scales with depth and never with the time to walk it. Nor does it change what the dungeon takes from its city, which is sized by its floors.

**Nothing adds floors to a dungeon or takes them away.** The project owner, 2027-01-01: "Then we'd change all the passives that remove floors", and, to the plan that those which add floors go as well, "Yes, build it". A dungeon has the floors it rolled. Until then six nodes of the empire tree and two city upgrades moved them, and a dungeon kept at least half of what it started with; what stands in their places is under the empire development tree, in section IX.

  

**A dungeon on the map follows the upgrades.** When the empire tree is changed, the walk of every dungeon already standing becomes what the tree makes it then. The tree cannot be changed during a walk, so the dungeon being walked is never changed under the player. A dungeon that stood on the map before dungeons became short was given the depth of the new range at the same place in it, and its timer kept the share it had left; one that was being walked kept its floors until it was finished.

  

**Hunting Grounds makes a dungeon stronger instead of shorter.** It stands in the Explorer branch where Charted Shortcuts stood, which removed a floor a point. The owner, 2026-12-30: "So the player could "juice" their dungeons by ramping the number of stronger enemies". For each of its 20 points, 2.5% of a dungeon's ordinary enemies become Elites, Legendaries or Heralds instead, in the proportion those three already have; at 20 points that is half of them. It acts in every dungeon of the empire, on every enemy whose rank is rolled, and a creature placed with a set rank is not touched. Points spent in Charted Shortcuts come back free.

  

**A floor is built on a grid of cells, and a cell is four metres.** How many cells is rolled per floor, between 32 and 48 on each axis, so floors differ in size and shape rather than all being the same square: 128 to 192 metres across. The grid decides which cells can be walked on before any art is chosen, and room pieces are placed onto the result afterwards. Deciding walkability separately is what makes two properties testable: the same seed always produces the same floor, and the stairs down can always be walked to.

**The Void's town is the one floor with a larger grid**, up to 62 cells on its longer axis (2026-12-23). It has as much ground to walk on as any other floor: the rest of its grid is depth. Two in three of the Void's ordinary dungeons are one on every floor (2027-01-01); `docs/DECISIONS.md` has its rules.

**War's battlefield is one size**, 40 by 26 cells inside its palisade, with four or five trenches across it and three ways over each (2026-12-23). Two in three of War's ordinary dungeons are one on every floor (2027-01-01); its rules are in the same document.

  

**More than one layout family carves that grid**, so floors differ by theme rather than all looking alike:

  - **Halls** — large rectangular rooms joined by corridors two cells wide.
  - **Caverns** — rounded chambers with no straight walls. Never more than 90% of the space inside its outer walls is open.
  - **Arena** — one open space. This is what a Horde dungeon is carved as, and nothing else is (a boss floor has a boss room instead; see below). A Horde dungeon carves one of these and fights all of its waves in it; see **Horde Dungeons** below.
  - **Lava Islands** — Demonic's open land: seven to nine islands of volcanic rock under ash, joined by roads of iron and stone, in a landscape whose dips hold rivers, lakes and pools of lava. Ash falls and smoke leaves the lava. Lava stops a walk, a dash and a push; leaps, blinks and shots cross it, and nobody falls in.
  - **Floating Town** — the Void's open land: a piece of a town over a dark depth, with streets, a square, yards, gardens and a chapel that holds the stairs. The torn edge stops a walk, a dash and a push; leaps, blinks and shots cross the depth, and nobody falls in.
  - **Battlefield** — War's open land: a field of mud before a city, with trenches right across it, three ways over each, engines, a camp and a palisade. A trench stops a walk, a dash and a push; leaps, blinks and shots cross it, and nobody falls in.

  

**One dungeon in three is carved as Caverns, and the rest as Halls**, every floor of a dungeon alike, which one drawn from the dungeon's seed; a Horde dungeon is an Arena. **Of Demonic's ordinary dungeons two in three are Lava Islands**, on every floor, and the third stays walled as the others are; its Quest dungeons, a Dungeon City and the Cataclysm's own dungeon keep their halls (`docs/DECISIONS.md`, 2026-12-25). **In the same way two in three of Death's ordinary dungeons are a silent settlement at night (2026-12-31) two in three of the Void's its Floating Town and two in three of War's its Battlefield (both 2027-01-01).** A dungeon that carries a row working only on Halls (Warzone Control Points, Soul Chains, The Labrynth, Lightforged Walls, Fragmented Reality) stays Halls. Which family each Cataclysm uses can still be chosen later. The owner, 2026-12-02, verbatim: "we need to make the floors actually procedurally generated. Right now they seem mostly the same and I can basically tell where the exit is going to be when I load in"; the coordinating session ruled Caverns for one dungeon in three the same day. Issue [#3036](https://github.com/sdubois777/Cataclysm/issues/3036).

**The player arrives in a random room, and the stairs are partway along the floor.** The stairs stand on a random cell from 70% of the longest walk from where the player arrived to its far end. The band was 50% to 80% from 2026-12-02; the owner moved it on 2026-12-03, reporting that the stairs were "appearing the next room over sometimes", and chose "Further only": "Move the band to 70%-90% of the walk. Nothing else changes. On a small floor this can still land close." Then: "for that stairwell distance fix, make the top end 100% of the walk". Until 2026-12-02 the two were the ends of the floor's longest walk, found from the grid's top-left, so the stairs were in the same quarter of the grid on most floors (71% of 400 Halls floors, measured in a Python copy of the generator) and the walk to them was the whole floor; partway along, no quarter holds them more than another and the walk is 70% or more of the longest. A floor divided into sections keeps the far end, because sections are built on it. The owner, the same day: "100+ floors of walking from one corner to the opposite one isn't fun." Issue #3036.

**Every floor with a boss has a boss room holding the boss and the stairs.** The owner, 2026-12-02, verbatim: "for Elite dungeons and normal dungeons anytime there's a boss, it should have it's own "Boss Room" with the stairs." It is a walled square of 10 to 12 cells (40 to 48 metres) with one doorway three cells wide, facing the way the player comes; the stairs stand against its far wall and the boss stands on them, as a floor's boss stood before; no other creature is placed in it but on a War floor, whose boss, the Champion, has a squad guarding it in the room (see **The Centurion**), and nothing carved later (a gated shortcut) opens a second way in or closes the doorway (a section line). An Elite dungeon has one on every floor and every other dungeon on its last; a Horde dungeon has none. The size and the doorway were ruled by the coordinating session on 2026-12-02 as its judgement. Issue [#3047](https://github.com/sdubois777/Cataclysm/issues/3047).

**A boss floor's stairs stay sealed until its placed boss dies.** The owner, 2026-12-02, verbatim: "in Elite dungeons the stairs should be disabled until the boss is beaten on each floor, and same for normal dungeons for the final floor. This rule obviously doesn't apply to horde dungeons." So every floor of an Elite dungeon and the last floor of any other cannot be left by its stairs while the boss at its exit stands, and the floor panel says so in a line "The floor's boss"; a Horde floor is never sealed this way. The Cataclysm boss floor and a Rift's last floor are sealed by their own boss under its own rule, and not twice. A load that puts back a living boss seals the stairs again. Issue [#3047](https://github.com/sdubois777/Cataclysm/issues/3047).

  

**No floor is a maze of single-file passages.** A passage one cell wide can only be left the way it was entered, and a floor built of them is tedious to cross. The narrowest corridor is two cells, no floor has a dead end, and how much of a floor is single file is measured rather than assumed.

  

**A floor is generated from the dungeon's seed mixed with the floor number.** So floor 7 can be built without floors 1 to 6 ever existing, a dungeon is the same when the player leaves and returns, a bug in a floor is reproducible from its seed, and only the floor the player is standing on has to exist. A dungeon of 150 floors costs nothing to hold. **A dungeon's seed is drawn for its run:** it is the dungeon's number within the run, mixed with a number the run draws from its own seed when it begins, so a new run does not walk the floors of the run before it, and one run's dungeon is the same each time it is entered or loaded.

  

## **Co-operative Play**

Up to four players share a dungeon run. Co-operative multiplayer is a Phase 2 item in the roadmap in section XV; the rules below are the design it is built to.

  

**Enemy scaling.** Enemy health and damage scale with the number of players in the session.

  

**Dying in a dungeon does not end that player's run.** A player who dies during a dungeon run becomes a spectator for the remainder of that run. They are not returned to the capital and no penalty is applied at the moment they die.

  

**The run is decided by the party, not by the individual.**

  - If every player is dead, the run has failed and the death penalty applies.
  - If at least one player leaves the dungeon alive, every dead team-mate is recovered. No death penalty applies to anyone.

  

This makes a surviving player's escape worth something to the whole party, and it makes a single death a setback rather than an ending.

  

**The death penalty is paid once for the party, not once per player.** A four-player wipe costs the same number of days a solo death costs, charged once against the shared empire clock. It is not multiplied by the size of the party.

  

**Party play is held to the same standard as solo play.** Enemy scaling with party size is not a formality. Co-operative play in this genre is commonly easier than solo play, because scaling is applied loosely and a group ends up feeling consequences a solo player does not. This game does not do that. A consequence a solo player would feel is a consequence a party feels too, and party scaling is set to make that true rather than to make group play comfortable.

  

**Over-corruption in a party.** The doubles produced by Worn Residue, described in section VII, follow the same rule. If the party wipes, every marked player is consumed. If at least one player leaves alive, nobody is consumed, and the marked players keep their residue and face their doubles again on the next dungeon.

  

## **Dungeon Types**

| Type | Description |
| :-: | :-: |
| Basic | Standard dungeon. Most common type. Hits its city once when its timer runs out, then leaves. |
| Quest | When its timer runs out it hits its host city with an ordinary dungeon's hit for that city, then its timer refreshes and it may move to an adjacent city. Required to challenge the Cataclysm. |
| Fallen City | Captured player city. Must be retaken to restore it. Higher floor count and multiple bosses. |
| Cataclysm | The final boss dungeon for the current run tier. Grows by one floor for every **ordinary** dungeon the player defeats, before it opens and after; Quest dungeons and retaken Dungeon Cities do not count, and the Last Stand takes none of the growth. Once earned it stands on no city: it never bites one and no timer runs on it. It is never a Cow Level or a Siege. It carries no dungeon modifiers. |

  

**The Cataclysm row above describes the floor dungeon the game builds today.** Ruled 2026-12-02 and 2026-12-04, not yet built (#3037): the Cataclysm dungeon becomes one boss arena per active Cataclysm, and the ordinary dungeons defeated become contributions to those bosses instead of floors. See "The Cataclysm dungeon as boss arenas".

  

### **Where a Quest Dungeon Moves To, and What It Takes With It**

A Quest dungeon's timer running out hits its host city. The city takes what an
ordinary dungeon's hit takes from a city of its tier, whatever the Quest
dungeon's own depth and whatever tier it was first placed on. If that hit fells
the city, the Quest dungeon is not absorbed: like every Quest dungeon standing on
a city that falls, for any reason, it moves at once to an adjacent city, keeping
its floors, its timer, its sub-type and the quest progress it carries, and its
timer refreshes because it has just hit. Otherwise the timer
refreshes to full and the dungeon **may move to an adjacent city** — adjacency as
section IX defines it, the rim's perimeter links included. It may only move onto a
city a surge could have put a dungeon on: one that is exposed, has not fallen,
and is not the Pillar. When no neighbour qualifies it stays where it is. A Quest
dungeon whose city has fallen cannot stay: when no neighbour qualifies it goes to
the nearest city, counted in lanes, that does. A player walking a Quest dungeon
whose city falls goes on walking it; the dungeon has only moved.

  

**The project owner spoke to this three times, and 2026-10-13 supersedes both
earlier lines.** On 2026-10-08, verbatim: "resolve means what happens when a
dungeon ticks down it's timer. Ordinary dungeons will do their city/population
damage, and then despawn. Quest dungeons will do their city/population damage,
and either refresh their timer and stay on that city, or potentially move to an
adjacent city. Fallen city dungeons don't have a resolution timer as they're the
enemies now." On 2026-10-09 the coordinating session recommended that a Quest
dungeon cost its city nothing when its timer runs out, and the owner accepted
that with the words "your rec on all the open questions". On 2026-10-13 the
coordinating session recommended that a Quest dungeon hit its city when its
timer runs out, at the size of an ordinary dungeon's hit for that city, then
refresh or move as before, and the owner accepted that with the words "your rec
on all three, continue". 2026-10-13 supersedes both: it reverses 2026-10-09 and
returns to the sentence of 2026-10-08.

On 2026-10-16, verbatim: "Quest dungeons don't go away when a city falls. They
just move to an adjacent city. So eventually they should be hitting something.
Other than that they work the same as any other dungeon but provide quest
progress and should probably be themed towards whatever the quest is for."
Until that day a Quest dungeon on a city that fell was absorbed with the rest.
Theming a Quest dungeon to its quest is a later item.

  

**"May" is a coin as well as a map.** A Quest dungeon that has somewhere to go
takes it **half the time**. The other half it stays where it stands and its timer
refreshes again. The draw is fresh on every timer, so a dungeon that has stayed
twice is neither more nor less likely to move on the third.

  

**Half the coin is not half the timers, and a reader needs both numbers.** About
a quarter of quest timers fire with nowhere adjacent to go whatever the coin
says, so a Quest dungeon in play actually moves on roughly **38% of its timers**
rather than 50%. Roughly one move in every two and a half timers: visible
without being constant. Measured before 2026-10-13, when a Quest dungeon's timer cost its city nothing; with the hit a city can fall under the dungeon, and this was not re-measured.

  

The share with somewhere to go was **75.2% to 77.5%** and the share of timers
that moved the dungeon **37.6% to 38.7%**, measured over four disjoint blocks of
1,000 simulated campaigns — 115,064 quest timers — at difficulty tier 1 with no
empire tree, the triage policy, and static surges of five dungeons every 120
days. Those are block ranges rather than an error bar: four blocks give a
spread, and two would give only a difference. The simulation's default is 24 every 90 days since 2027-01-01 (12 and then 8 every 90 from 2026-10-16, 5 every 90 from 2026-10-13); these figures are at 5 every 120 and were not re-measured.

  

**The figure recorded when the chance was ruled was 37%, and it was measured on
a different game.** That run predates both tying the active Cataclysm count to
the difficulty tier and opening the Cataclysm dungeon at half of them, and each
changes how long a campaign lasts and therefore how much of it is spent in
territory a Quest dungeon can still move through. The chance itself did not
change: take-up over the timers that had a choice measures 49.8%, which is the
coin.

  

**A Quest dungeon carrying a Siege will not move onto a city that already has
one.** "Max 1 per city", in the Dungeon Sub-Types table below, governs where a
Siege may **stand** and not only where one may be created — two Sieges on a city
would take its daily share twice through a route the design describes nowhere. A
besieged city is therefore not among the destinations offered; the dungeon takes
one of its other neighbours instead, and stays where it is when none of them is
free. **Nothing else is refused a besieged city.** The cap counts Sieges, not
dungeons, so a Quest dungeon carrying any other sub-type walks in freely.

  

**A dungeon that moves is the same dungeon.** It keeps its **floor count**, its
**resolve timer** and its **sub-type**. Nothing about it is rerolled by the move;
only which city it is standing on changes. A player who has scouted an 8-floor
Siege on their eastern Bulwark and finds it on the Outpost beside it the next
morning is facing the same 8 floors, on the same clock, with the same rules.

  

**What its timer costs is set by the city it stands on.** When a Quest
dungeon's timer runs out, its host pays what an ordinary dungeon of typical
depth takes from a city of the host's tier, whatever the Quest dungeon's own
floor count. An ordinary dungeon's hit scales by its floors
against a typical dungeon of its kind **on the tier of city that spawned it**. A dungeon that moves is
not re-measured: it is as deep as it always was.

  

Its timer follows its depth as an ordinary dungeon's does: a deeper Quest dungeon waits longer between hits.

  

## **Dungeon Sub-Types**

| Sub-Type | Description |
| :-: | :-: |
| Timed | Failing the time limit is treated as dying. Killing enemies adds time. Rewards scale with clear speed. |
| Horde | Two enemy waves for each floor. |
| Sacrificial | Double modifiers. Player can sacrifice materials to remove the extra modifiers, or accept them for bonus rewards. |
| Elite | Every floor ends with a boss fight. |
| Siege | Deals 1% damage to city defenses and population per day while active. Increases in power by 2.5 points per day. Pauses city upgrades. Max 1 per city. A Quest dungeon does not roll a sub-type: its Cataclysm fixes it (below), and only War's are Sieges. A War Quest Siege does a quarter of this damage, its growth counts only the days it has stood on the city it stands on now, and a wave brings at most two (see World War). |
| Volatile | Dungeon modifiers change every floor. |
| Cow Level | Enemies drop twice the gear: every kill's rolled gear drops are rolled twice. Gear and gems roll rarity at the next difficulty tier's rates, and at the last tier at its own. Time to complete is doubled and cannot be reduced. The nodes that lower run time do nothing in it. |

Each Cataclysm's Quest dungeons are one sub-type, not rolled: War, Siege; Death (Dead Rising), Horde; Demonic (Hell on Earth), Sacrificial; Pestilence, Timed; Famine, Sacrificial; Chaos, Volatile; Celestial (Heaven's Wrath), Ascendant; Void (The Void), Hollow. Ascendant and Hollow are new sub-types, and an ordinary dungeon never rolls either. The Hollow's rule is under The Void. The Ascendant's rule is under Heaven's Wrath. The simulation stands in for it with one more average modifier a floor, down to four; it does not model the Edicts, their strength, the Core or the Edict left on a city. The owner, 2026-10-16, verbatim: "Oh I should be more clear. War quest dungeons WILL be sieges. Each cataclysm's quest dungeons will be one specific type." and "We probably need to come up with two more sub types. Also, I really thought you would have picked horde for dead rising... as the whole undead zombie swarm thing kinda makes sense there. I assumed hell on earth would be Elite." and "I kinda like Ascendant more. Any argument against?" Demonic's was Elite until the owner changed it, 2026-12-02, verbatim: "I know we just changed demonic rifts to always have 8 modifiers, but I think instead they should just be sacrificial dungeons. Same effect, less overwhelming on low tiers."

  

## **Timed Dungeons**

**A Timed dungeon has a clock, and the player dies when it reaches 0:00.** The clock is at the top of the screen for the whole walk, and it is red with 30 seconds or fewer left. The figures are set so that a median walk ends with about a quarter of its time left. They come from 56 walks of the owner's play in tiers 1 to 4; tiers 5 to 8 have not been measured and keep tier 4's figure. `docs/DECISIONS.md`, 2026-12-30, has the measurements. The project owner, 2026-12-27: "Timed dungeons are way too generous".

| Difficulty tier | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: |
| Seconds each floor gives | 200 | 110 | 110 | 90 | 90 | 90 | 90 | 90 |

- **Floors give time.** A floor gives its seconds when the player reaches it. At tier 1 the first floor gives twice its seconds, because a new character is slowest there. The last floor gives 45 seconds more, for its boss. The dark floor under a chasm is a floor and gives its seconds.
- **Kills give time.** Each enemy killed by the player, or by anything of the player's, gives 0.25 seconds at every tier. An enemy that gives no loot and no experience, because it was raised or summoned, gives no time.
- **What is left carries over** to the next floor, and there is no upper limit.
- **At 0:00 the player dies**, whatever they wear, and it costs what any death in that dungeon costs. It never counts as a kill by the corrupted double.
- **The clock stops when the last floor's boss dies**, so the player can pick up its loot and leave without hurry.
- **More time left, more items from the last boss.** The boss of a dungeon's last floor is sure to drop some items in any dungeon, and this counts those. With 25% or more of all the time given still left as it dies, it is sure to drop half as many again, rounded up. With 50% or more, it is sure to drop twice as many. The added items are one rarity below the tier's best. Nothing else a dungeon gives changes: not the boss's other drops, gold, experience or any other kill. A line under the clock says how many items the boss would be sure to drop now.
- **The clock stands still while the game is paused**, and every menu pauses it. It runs under the floor map and while a floor object offers the player a choice.
- **The time left is saved with the game.** A loaded walk goes on with the seconds it was saved with.
- **Pestilence's Quest dungeons are Timed and follow the same rules.**
- **A Cataclysm's boss dungeon has no clock**, also when it is Timed.

**The empire map and the city screen only name the type**, "Timed dungeon", as they do for every other type. The project owner, 2026-12-27: "we don't need the long explanation on the empire map screen for them. Just say it's a Time dungeon like we do with all the other types." In the dungeon the clock itself is at the top of the screen.

  

## **Horde Dungeons**

**A Horde dungeon is one arena, and it has two waves for each of its floors.** A Horde dungeon of five floors is ten waves fought in one open space: 6 to 10 on an Outpost, 12 to 20 on a Bulwark, 22 to 30 on a Sanctuary. The floors are not separate carves; the space is carved once and the waves come to the player in it. Two waves are one floor everywhere: in the walk, where a wave costs half of what a floor does, in the timer, in how strong the creatures are and in what they pay. In the owner's own play a wave took 48 seconds and a floor 102 (the middle of 175 waves and 335 floors, 2026-12-31), so two waves take about as long as a floor. Until 2027-01-01 a wave was a floor. This is what makes the sub-type table's sentence and the four rules below true at the same time.

  

**Four rules decide how a Horde dungeon plays.**

  - **The waves walk in.** Enemies are not standing on the floor when the player arrives. Each wave arrives while the player is in the arena.
  - **The next wave spawns when 10% or less of the previous wave remains.** It is not on a timer. Ten percent is rounded down, so a wave of forty lets the next in at four still standing and a wave of seven has to be finished off — one survivor of seven is 14.3%, and 14.3% is not "10% or less".
  - **Enemies have a much larger aggro range in a Horde dungeon**, so they all always run towards the player rather than waiting to be found. Every creature keeps its own notice distance and the arena multiplies it, so a Corrupted Sentinel still notices from further than an Imp does. The multiplier is set from the size of the arena: the creature that notices from closest must still reach the far corner of the largest arena that can be carved.
  - **The floor is one big open space, and the enemies spawn around its outside and rush inward.** They ring the rim of the arena rather than gathering at one point, so the player cannot walk around the crowd and fight a corner of it.
**The arena is smaller than an ordinary floor, and its waves are not.** Its sides are 30% shorter than an ordinary floor's, 22 to 34 cells (88 to 136 metres) where an ordinary floor rolls 32 to 48, about half the area; a wave on the arena asks for 1 / (0.7 x 0.7), about 2.04 times, the ordinary density of creatures, so it holds about as many creatures as before in about half the space. No creature of the wave is placed within 6 cells (24 metres) of where the player arrives, where an ordinary floor keeps 8 (32 metres): the same keep-out shortened with the sides, still further than any creature notices from (16 metres). The owner, from a play test on 2026-12-02, verbatim: "Horde dungeons are better, but now that the spawn rate is slower, we should shrink the arena by like... 25-50%." The coordinating session set 30% shorter per side, one constant to tune (`FCataclysmFloorGenerator::ArenaSideShare`), and ruled the same day that the waves keep their size: the owner asked for a smaller space because waves now trickle in, not for fewer enemies. It ruled the second half on 2026-12-02 as well, after the first test run: only a wave is crowded, since in play an arena only ever holds a wave, and the keep-out shortens with the sides. Issue [#3020](https://github.com/sdubois777/Cataclysm/issues/3020).

  

**A wave's packs are half their ordinary size, and the wave arrives in groups as fast as the player kills.** The owner,
from a playtest on 2026-11-28: "we need to change horde dungeons. I think we should halve the enemies that spawn in, and
maybe make each wave more of a trickle in instead of all at once. It's impossible right now." And the same day: "Is there
a way to make the horde spawning adaptive? For instance, if you just murder everything on screen in 1 second it spawns
them faster? And on the other hand, if it's taking you 5-10 seconds to clear some enemies it slows? That would be
amazing".

  - **Half, by halving each pack.** A wave has as many packs as the arena's density would otherwise place, around the
    same points of the rim, and each is half its ordinary size, rounded down and never below one: ten Imps become five,
    and a pack of one stays one. The owner's ruling of 2026-11-28, verbatim: "Halve pack size (Rec.)". Halving the
    number of packs instead was measured to leave a small floor's wave bunched on one side. A pack's escort and the boss
    of the last wave are not halved.
  - **In ten groups.** The first group arrives as the wave begins. The next arrives once at least 1 second has passed
    and no more than two groups' worth of the wave is still alive, so a player who kills fast brings the next group
    sooner; or after 8 seconds whatever is alive, so a wave never stalls. Each group still appears around the rim.
  - **The 10% rule waits for the whole wave.** The next wave is not judged until every group of this one has arrived.

  The 1 and 8 seconds, the ten groups and the two-group cap are first figures, to be tuned after play.

**What is left of a wave keeps fighting.** The tenth that the next wave does not wait for is not removed. Those survivors stay in the arena, so the pressure a player is under builds across the waves rather than resetting with each one.

  

**A Horde dungeon has no stairs until its last wave is cleared.** The way to the next floor is beating the wave in front of you.

  

**The last wave is cleared rather than thinned.** The ten percent rule says when the *next* wave spawns, and after the last wave there is no next one. So the last wave has to be killed to the last creature, and killing it opens the way out. The dungeon's boss stands in that last wave, because every dungeon has a boss on its final floor and a Horde dungeon's final floor is its final wave — ending the dungeon at a tenth remaining would let a player beat it with the boss still standing.

  

**A cleared arena keeps the player, and a stairwell opens in its middle.** The owner, 2026-12-06: "Horde dungeons should get an exit stairwell in the middle and not automatically kick you out when the waves are killed so you can loot". Killing the last wave does not take the player out of the dungeon. A stairwell opens on the free floor cell nearest the arena's middle, and walking into it clears the dungeon, with the same rewards and result clearing the last wave gave before. The stairs take the player on contact, so none opens under the player, and drops lying within its reach are moved just outside it. A death before the player reaches the stairwell loses the dungeon, as a death on any dungeon's last floor does.

**Seventeen dungeon modifiers are never drawn for a Horde dungeon**, because they cannot work in one arena of waves. The project owner, 2026-12-27, named three: "Supply wagon probably shouldn't spawn in horde dungeons", "Blood Bond can't spawn in horde dungeons, or at least shouldn't be counted in order to finish the dungeon..." and "Demonic Guide shouldn't spawn in horde dungeons". The other fourteen were found by reading every modifier's rule against the arena (2026-12-30).

| Why it cannot work | Modifiers |
| :-: | :-: |
| It needs a way to walk | Supply Lines, Demonic Guide, Funereal Procession |
| Its enemy cannot die, and the last wave has to be cleared | Blood Bond |
| It closes or changes the stairs, which open only after the last wave | Blood Gates, Infernal Seals, Sanctioned Passage, Unstable Portal |
| It is never placed in an arena, or waits for a floor to be cleared | Abyssal Rifts, Those in the Dark, Trial of Endurance, Plague Convergence |
| It needs halls | Lightforged Walls, Fragmented Reality, Soul Chains, The Labrynth, Siege Lines |

A Horde dungeon that already carries one when a save is loaded loses it, and the danger it added.

  

**The hunters a modifier raises belong to the arena, not to its wave.** Issue #3227, ruled by the coordinating session under the owner's delegation, 2026-12-09, after the owner's play: "No reaper modifier in horde dungeons? It should be allowed", and "The corrupted double modifier was on my horde dungeon as well, however it wouldn't show up till the final wave". Each wave counts as a floor for the day and the floor number, but The Reaper, the Corrupted Stalker and the corrupted double keep their clocks and their bodies from one wave to the next in the same arena, and only a real floor change starts them again. So The Reaper comes ten seconds into the arena, on whichever wave that is, and one Reaper stays for the whole arena; the Stalker and the double come a minute into the arena rather than a minute into one wave, which a quick wave never lasted. **The Reaper leaves when the last wave is cleared** and is never raised again in that arena, so the player loots the cleared arena without it. A save loaded part way through an arena starts these clocks again, as a load does on any floor.

  

## **Dungeon Modifiers**

Dungeon modifiers apply to a **whole dungeon**, and are separate from the enemy modifiers in section X, which apply to an individual enemy.

  

A dungeon carries **one modifier per difficulty tier**, so a tier 8 dungeon carries eight. A Sacrificial dungeon carries double that, which the player may either shed by sacrificing materials or keep for bonus rewards.

  

**Ruled 2026-12-06, not yet built: a dungeon's modifiers come half from the Cataclysm that sent it.** Every dungeon
keeps one main Cataclysm, the one that sent it. Half its dungeon modifiers, rounded up, come from the main
Cataclysm's list; the rest are spread as evenly as possible over the other active Cataclysms: no other Cataclysm gets a second before each has one, and when they do not divide evenly, which ones get the extra is picked at random. At tier 2 that is
1 and 1; at tier 3 it is 3 modifiers, 2 from the main Cataclysm and 1 from one of the other two. A Sacrificial dungeon
carries double the modifiers and splits them the same way. At tier 1 there is no other Cataclysm, so every modifier is
the main one's. The project owner ruled it on 2026-12-06 with the mixed-Cataclysm enemies under "Enemy Modifiers", and
said: "This work doesn't need to be done now btw, I just wanted to clarify it all before we got too far ahead".
**Today's game does not do this**: `UCataclysmDungeonModifierRules::PoolFor` pools the columns of every active
Cataclysm, each with an equal chance. `docs/DECISIONS.md`, 2026-12-06.

  

**Each dungeon modifier carries a weight**, and the sum of the weights on a dungeon is the Modifier Score in the Enemy Score formula in section X. This is how a dungeon modifier makes the enemies inside it harder, and it is why dungeon modifiers are scored where enemy modifiers are not: an environmental effect applies to everything in the dungeon, so a score is the only way its difficulty is expressed.

  

## **Corrupted Stalker (Dungeon Modifier)**

While this modifier is active, one corrupted former player character is placed in the dungeon. It hunts the player across floors rather than waiting to be found.

  

**Where they come from.** Every character consumed by Worn Residue, in any player's game, is snapshotted into a shared table of corrupted characters. A dungeon carrying this modifier draws one entry from that table at random. The snapshot holds class, level, passive tree allocation, equipped items with their rolled affixes, and skill setup — enough to rebuild the character as an enemy that fights with player skills rather than a monster ability list.

  

**Scaling.** The drawn character is rebuilt at the tier of the dungeon it appears in, not the tier it was consumed at. The target is the peak of player power for that tier: level, item level, affix tiers and residue are all set so that the rebuilt character's Power Score matches what a character at the top of that tier would have.

  

**This works in both directions.** A character consumed at tier 8 and met at tier 1 is brought down to peak tier 1. A character consumed at tier 3 and met at tier 7 is brought up to peak tier 7. The downward direction stops a player getting a high-tier character consumed on purpose and then farming its equipment at a tier where the fight is trivial, which matters more than it looks: being consumed costs the run and not the character, so deliberately feeding a character into this table is cheap. The upward direction is the more common case, and it is what stops a tier 1 player being handed a peak tier 8 enemy.

  

**It walks at its own build's movement speed**: its class's figure with its gear and its passives, worked out as the player's own is. What slows or speeds up any other creature does the same to it. The corrupted double of section VII walks at the player's speed by the same rule. The project owner's decision of 2026-12-21; until then both walked at 6 metres a second, faster than any class walks before gear.



**Drops.** On death it drops its equipped items, at the tier it was rebuilt to rather than the tier it was consumed at. This follows the Rogue Exiles in Path of Exile, which drop one item from every equipment slot and are one of that game's most reliably interesting random encounters.

  

**The snapshot supplies the shape of the equipment and none of its numbers.** Which affixes sit on which base item comes from the consumed character, as do its class, level, passive allocation and skill setup. Every affix value is generated at the encountering player's tier from the game's own affix tables.

  

**That is forced by the scaling rule rather than added to it.** Equipment cannot be raised from a low tier to a high one by multiplying stored numbers, because affix tiers have defined value ranges, so raising an item means rolling new values inside the higher tier's range. Running the same generation downward costs nothing and buys something else: an entry in the shared table can never carry a number the game would not itself have produced, so the table is not a route by which an item with impossible values reaches another player's game. Matching a target Power Score does not achieve that on its own, because a target can be met with one extreme value offset by weak ones elsewhere, and a single extreme value is worth having by itself once the auction house exists.

  

**Network.** The game ships an offline mode. It is a commitment rather than a possibility, and it covers the whole game rather than parts of it. This modifier reads the shared table, which offline play has no access to, so an offline character never contributes a snapshot to that table and never draws one from it.

  

**Offline, the slot is filled from the authored pool rather than left empty.** The dungeon still carries the modifier and the encounter still happens; only the source of the character changes. The authored entries described under Seeding below exist for the launch case and serve this one as well. Nioh, Dragon's Dogma 2 and Deathloop all substitute an authored or game-controlled stand-in for missing player data rather than removing the content, and this follows them.

  

The over-corruption mechanic in section VII works offline in full, because the double a player fights at their own threshold is built locally from their own character.

  

**Seeding.** The shared table is empty until the first character anywhere is consumed. It ships with authored entries so the modifier is not blank at launch.

  

**Weight 20, the top band.** The Dungeon Modifiers sheet in `docs/All_Things_Cataclysm.xlsx` holds 123 modifiers with weights of 5, 10, 15 and 20, and this is one of the fourteen at 20. That band holds the modifiers that change how a floor is played rather than how hard it hits — Edict of Silence stops all skill use for 15 seconds at a time, Reality Twister adds a random modifier to the dungeon every 30 seconds — and an enemy carrying a real player's class, level, passive allocation, equipment and skills belongs with those.

  

**Its Cataclysm Type is Generic**, which means it can appear in a dungeon of any of the eight. That is not a new category: the enemy modifier table already uses Generic for the ten modifiers that are not tied to one Cataclysm. It is the right value here because the pool this modifier draws from holds characters consumed in every Cataclysm, so tying it to one would misdescribe it. It is the first dungeon modifier to use Generic, and the only one.

  

**It can have a skill no player has.** A row of the weapon skills whose weapon type is "Stalker" takes the place of the players' row of the same damage type and slot in a Stalker's kit, and no player's list shows it. There is one: Undertow, the Void's aura until 2026-12-22, which drags every enemy within 8 metres 2 metres closer every 6 seconds. The owner's page of 2026-12-21 let Ysolde the Starless keep it.

  

**How often it appears: one dungeon in twenty.** Every dungeon has an independent 5% chance of carrying this modifier, whatever its Cataclysm Type and whatever fills its modifier slots; it is never drawn into a slot, and it still adds its weight of 20 to the dungeon's Modifier Score — the project owner's decision of 2026-09-05, recorded in `docs/DECISIONS.md` under "2026-09-05 (recorded 2026-10-24) — The Corrupted Stalker is granted by a flat 5% chance on any dungeon, outside the modifier slots".

  

## **Abyssal Rifts (Dungeon Modifier)**

Abyssal Rifts is a Demonic dungeon modifier of weight 10. Its row reads: "Portals to the Abyss tear open across the dungeon, several to a floor. From the moment you enter, each rift sends a demonic creature every 3 seconds to hunt you down, leaving a trail back to its source. A rift is a boss with great health that must be destroyed to stop it, and the creatures it sends grow stronger the longer it stays open. The rewards increase with each rift destroyed." It is the project owner's redesign of 2026-11-23 (issue #2864), which replaced a single rift that opened near the player and closed when its three waves were killed in time. `docs/DECISIONS.md` records the owner's words and why each figure below was chosen; every figure but the three seconds is a judgement.

  

**Two rifts on a floor, three on a large one.** A floor whose plan is 40 by 40 cells or more holds a third, so the hunters stay about as thick on the ground on a large floor as on a small one. They stand where the other floor sources stand, at least 20 metres from the entrance and from each other. A Horde arena has none, because its waves already come to the player.

  

**A rift is a Boss the player can target and kill.** It is placed at the Boss rung, with twice the health the floor's enemy score gives an average creature at that rung, because it neither moves nor strikes back and so takes every blow aimed at it. It has no brain and no attack, and says "Rift" under its health bar.

  

**From the moment the player enters, each rift sends a hunter every 3 seconds.** A hunter is one of the floor's own kinds that can walk, at Common, placed beside its rift. It notices the player from anywhere on the floor and walks to them, so the line of arriving hunters leads back to the rift. A rift keeps at most six of its own hunters standing; one killed is replaced on the next beat. Hunters pay nothing and are not counted among the floor's creatures, because a rift left standing never stops and would otherwise be a limitless source of loot and experience.

  

**The longer a rift stands, the stronger its hunters.** Each 15 seconds it has stood gives the hunters it sends 10% more health and damage, to at most twice their own figures after two and a half minutes. A floor left alone for a long time is therefore harder, and never harder than that.

  

**Killing a rift stops its hunters**, and the ones it already sent stay and keep hunting. Each rift killed is a success, worth +10 magic find, to at most +100. Successes count across the dungeon, and end on leaving the dungeon or at the player's death.

  

## **Dungeon Score Formula**

A dungeon's score is **its middle floor**, with that floor's six rarity scores collapsed into one number by how common each rarity is.

  

Dungeon Score = round( (Common × 0.6) + (Elite × 0.2) + (Legendary × 0.15) + (Herald × 0.04) + (Boss × 0.01) )

  

**The middle floor, not the first or the last.** A dungeon's difficulty is what a player meets on average across it, and the Enemy Score formula in section X makes depth the thing that raises difficulty, so the middle floor is the average by construction.

  

**The five weights price a floor by how common each rarity was when the model was written, and they sum to 1.** Cataclysm Boss is absent because it does not appear on an ordinary floor. Since 2026-12-02 what spawns is drawn from its own weights, which keep the same danger (below).



**What actually spawns is drawn from its own weights, and they keep the score's danger.** Each enemy the game
places draws its rarity from Common 0.59, Elite 0.2, Legendary 0.15, Herald 0.06, Boss 0 and Cataclysm Boss 0: a Boss
is never rolled but placed, at the exit of a floor that has one, as a Cataclysm Boss is placed at the end of a
Cataclysm dungeon. The owner, 2026-12-02, verbatim: "Bosses should only appear at the end of every dungeon, or in the
case of Elite dungeons, in a boss room at the end of every floor guarding the stairs." The coordinating session ruled
the figures the same day: the Boss rung's 0.01 moved to Herald and 0.01 came from Common, so a rolled creature's
average rarity weight is still 0.034 of a tier width and a floor is as dangerous as its score says. **The Dungeon
Score keeps the five weights above, untouched**, because they are a port of the authoritative model. The spawn weights
reach the engine as the SpawnWeight column of `game/Data/EnemyRarities.csv`, generated from the model, and
`UCataclysmEnemyRarity::RollRarityStep` is what draws. From 2026-08-19 (issue #508) until 2026-12-02 (issue #3047) the
spawn weights were the score's five.



**Each enemy draws independently; a floor is not given an exact count of each
rung.** Diablo II does the opposite -- its `Levels.txt` gives every area a
`MonUMin` and `MonUMax`, "Minimum - Maximum Unique and Champion Monsters Spawned
in this Level" -- and that guarantee is worth having on a floor holding dozens of
creatures, where the variance would show. It is not what this does yet, because
there are no dungeon floors to hold a count. `DECISIONS.md` records where a
minimum would go if it is wanted.



**A Cataclysm Boss is placed, not drawn**, which is what the sentence above
means in practice: its weight is zero and a weight of zero cannot come up.

  

**There is no Rare tier.** An earlier version of this formula weighted Rare at 0.15; that rarity does not exist. The 0.15 belongs to Legendary, Herald takes 0.04 and Boss 0.01. See section X.

  

## **Destructible Environment**

The environment reacts to damage through the physics system, not through authored responses to particular events. Anything built as a fracturable asset breaks when it is hit, by whatever hit it, according to the force applied and its own material.

  

**There is no per-event authoring.** A meteor, an explosion, a melee swing and a stray projectile all resolve through the same system. A new skill, a new enemy attack or a new environmental hazard needs no destruction work of its own; it damages things and things break. Each destructible asset is prepared once, and after that it reacts to everything in the game.

  

**What is destructible.** Walls, pillars, statues, railings, furniture, hanging fixtures, ceiling sections, and decorative layers sitting on top of the floor.

  

**What is not.** The walkable surface itself. Ground that the player and enemies stand on keeps its shape and stays navigable for the whole dungeon. Scorching, cracking, scattered rubble and settled debris appear on it. Holes, pits and impassable gaps do not.

  

**Why the walkable surface is excluded.** Not because the engine cannot do it. Unreal Engine 5.8 does update navigation when a fracturable asset breaks. The reasons are latency and cost, and they were read out of the engine source rather than assumed:

  - The automatic update runs on a fixed 256-frame cycle per destructible asset. At 60 frames per second that is up to roughly four seconds between a floor breaking and enemy pathing reflecting it. Enemies would keep walking over a hole that is already there.
  - Removing that delay means triggering a navigation rebuild explicitly on every destruction event that matters, which puts that rebuild directly in the path of combat.
  - The project's navigation would also have to change from static generation to fully dynamic, which turns every navigation rebuild into a runtime cost instead of a build-time one.

Keeping destruction off the walkable plane avoids all three, and it costs the player nothing they would notice: everything they hit still breaks.

  

**Cost is governed by how much is moving, not how much could break.** A dungeon may hold a large number of fracturable assets cheaply, because the expense is in pieces actively simulating rather than pieces that exist. The controls are a cap on how many pieces simulate at once, and putting debris to rest or removing it once it settles.

  

**Terrain is not deformable.** The player cannot dig, tunnel, or cut a new path through ground or rock.

  

The reasoning behind these choices, and the measurements still needed to confirm them, are recorded in `DECISIONS.md`.

  

# **IX. City Management and Empire Building**

## **Overview**

A major aspect of Cataclysm is the management of the player's empire. The empire consists of 12 Outposts, 8 Bulwarks, 4 Sanctuaries, and the Pillar at its centre. Players must fight off dungeons to prevent city loss while working toward the Cataclysm boss dungeon. This requires strategic city upgrade decisions, empire tree investment, and time management to ensure the capital isn't overrun.

  

## **City Tiers**

**The empire is a diamond lattice of 25 cities, four rings deep, with the Pillar
at the centre.** Ring N holds exactly 4N cells, so the counts below are a property
of the geometry rather than a separate decision.

| Ring | Tier | Count | Minimum floors if captured |
| :-: | :-- | :-: | :-: |
| 0 | **Pillar** | 1 | losing this ends the run |
| 1 | **Sanctuary** | 4 | 16, and at most 20 |
| 2 | **Bulwark** | 8 | 12, and at most 15 |
| 3 | **Outpost** | 12 | 8, and at most 10 |

**At difficulty tier 1 a dungeon's creatures hit harder the further in its ring.** Their damage is multiplied by 0.05 in
a dungeon rolled on an Outpost, 0.10 on a Bulwark and 0.12 on a Sanctuary. The Cataclysm boss dungeon, the only dungeon
that stands on the Pillar, takes 0.07: the one exception to the rise, because the characters that win soonest reach it
soonest and at the lowest levels. The ring is the one the dungeon's depth was rolled on, so a Quest dungeon that moves
keeps it, as it keeps its depth. Health, armour and the experience a kill grants do not change with the ring. **At
difficulty tier 2 the same ratios hold on a larger base**: 0.1842 on an Outpost, 0.368 on a Bulwark, 0.442 on a Sanctuary
and 0.258 on the Pillar, since 2026-12-20, when the project owner chose "Flat 11.7x now": 11.7 times the 0.0157, 0.0314,
0.0377 and 0.0220 tier 2 had from 2026-12-19. **From tier 3 the same ratios hold, on each tier's own figures**, scaled
from tier 2 by the project owner's ruling of 2026-12-21: "the t2 difficulty felt good. Probably good to scale it through
the rest of the tiers". Each tier's Common hits 1.5435 times and has 1.485 times the health of the tier before's: the
owner's character grew 1.47 times in health and about 1.35 times in damage a blow from tier 1's boss win to tier 2's
middle floors, that growth was carried to every later tier because nobody had played past tier 2, and against it each
tier's enemies hit 5% harder and had 10% more health than the tier before's. Until then tiers 3 to 8 stood on a line from
0.429 to 1.00, the same on every ring, which made tier 3's Common hit 5.9 times tier 2's.

**Re-fitted from the owner's play on 2026-12-30.** The project owner, 2026-12-27: "Definitely need to fix the difficulty
in tiers 3+. It feels like i'm just breezing through 3 and 4." In the owner's logs the enemies of tiers 3 and 4 dealt 26%
and 14% of the character's health a minute, against 48% in the part of tier 2 that felt good, and the first blow killed
85% of the Commons, against 57%. So tier 3 has twice the damage and twice the health it had, and tiers 4 to 8 have 2.8
times the damage and 2.5 times the health; tiers 5 to 8 take tier 4's step, a judgement, because nobody has played them.
**A floor's own boss gets the health and keeps its blows**: at the Boss rung the damage is multiplied by 0.50 at tier 3
and 0.36 from tier 4, because one of its critical blows already took 35% of the owner's health. That cut is not made in a
Cataclysm boss dungeon, whose arenas size their bosses' blows themselves (section XI).

| Tier | Outpost | Bulwark | Sanctuary | Pillar | Health multiplied by |
| :-: | :-: | :-: | :-: | :-: | :-: |
| 3 | 0.2242 | 0.4484 | 0.5381 | 0.3139 | 1.453 |
| 4 | 0.2657 | 0.5314 | 0.6377 | 0.3720 | 1.720 |
| 5 | 0.2372 | 0.4743 | 0.5692 | 0.3320 | 1.799 |
| 6 | 0.2108 | 0.4217 | 0.5060 | 0.2952 | 1.848 |
| 7 | 0.2344 | 0.4687 | 0.5625 | 0.3281 | 2.130 |
| 8 | 0.2624 | 0.5247 | 0.6297 | 0.3673 | 2.530 |

The damage figures do not rise every tier because the design's score does not grow evenly between tiers; the hit built
from them does rise every tier. The health figure multiplies the creature the game builds and not the design's creature
in this section, which every affix value is fitted to. The Herald and Legendary half holds at every tier.

The project owner chose the rise by ring on 2026-11-19, over a rise with the character's
level and over leaving tier 1 flat (issue #2749); each figure is measured, and `docs/DECISIONS.md` has the measurement.
The Bulwark's, the Sanctuary's and the Pillar's were 0.11, 0.13 and 0.10 until 2026-11-24, when the surge rulings of
issue #2865 brought more waves and the same measurement found these; they are provisional until the gear drop rarity
fix (issue #2853) lands, when it is run again.

  

**"City" is the general word for a place on the map at any tier. It is not a tier
name.** A Bulwark is a city and so is an Outpost.

  

**"The capital" is the hub inside the Pillar, not another name for it.** The
Pillar is the city at ring 0, with defence and population like any other city.
The capital is the settlement the player walks around between runs, where the
NPC services in section IX are. Losing the Pillar ends the run and takes the
capital with it.

**What the capital is, as a space.** One hub level, not a town to explore: a
walkable interior inside the Pillar holding the services the Capital Services
table in section IX lists (the Enchanter, the Smith at the Cataclysmic Forge,
the Jeweler, the Auction House, the Trainer, the Side Quests board and the
stash), each a short walk from where the player arrives, and overlooking the
empire so the burning map is visible from inside it. It has no enemies, no
timer of its own and no procedural layout; every service costs days, as the
Capital and Crafting section says, and the hub exists to make that cost
legible rather than to be a place in itself. Ruled 2026-09-14 under the owner's
delegation, issue #34, which had asked for the capital's layout since the
document was written.

  

**Distance is counted in rings.** Every lane runs orthogonally in lattice space
and changes the ring by exactly one, so a city's ring is also its distance from
the Pillar. "Within 2 rings of the Pillar" means the four Sanctuaries and the
eight Bulwarks — twelve cities.

  

**Two cities are adjacent when the map links them, which is not only the lanes.**
A city's neighbours are the cities one ring further out, the cities one ring
further in, and — for an Outpost on the rim — the Outposts beside it along the
rim itself. Those last are the curved edges of the diamond. They are adjacency
and they are not lanes: nothing reaches the Pillar through them, so they take no
part in exposure and a city is still shielded only by the cities outside it.

  

**This was previously stated the other way and the difference is not cosmetic.**
This section used to say adjacency was orthogonal, which excludes the rim links.
A Quest dungeon relocates to an adjacent city, so the two readings are two
different games: measured over 926 quest timers in 30 campaigns, a Quest dungeon
has somewhere to go **79.5%** of the time with the rim links counted and **69.1%**
without, a third of all observed moves used one, and a Quest dungeon standing on
an intact rim could never move at all without them. Anything else that reads "and
its neighbours" — a passive, a city upgrade, a Cataclysm effect — takes the same
definition. Measured before 2026-10-13, when a Quest dungeon's timer cost its city nothing; with the hit a city can fall under the dungeon, and this was not re-measured.

  

## **City Upgrades**

Each city has upgrade slots (3 normally, 2 on Heretic difficulty). Upgrades affect defenses, population, dungeon timers, and other city-specific stats. Strategic allocation of upgrade resources is one of the primary meta-decisions of each run.

**A city upgrade costs gold, and takes days to build.** The project owner ruled on 2026-11-18 that city upgrades are the first thing gold buys. The same day they kept upgrades instant, and on 2026-11-21 they reversed that: "They need build times. Probably based on their tier." An upgrade at upgrade tier 1 takes 6 days, at tier 2 12 days and at tier 3 24 days, whatever the difficulty tier. The gold is paid and the slot taken at purchase, and the upgrade does nothing until it is finished. A Siege on the city or the city's fall pauses the build, a build cannot be cancelled, and a city builds one upgrade at a time. The city screen lists the upgrade being built with its days left and the day it will be ready, each offer shows its days to build beside its price, and the other offers say that a city builds one at a time. Issue #2825; `docs/DECISIONS.md` records each judgement. The empire tree's Scaffolding, Rapid Renovation and Rapid Funding act on these days (issue #2832): Scaffolding halves the price, after the other price nodes, and doubles the days; Rapid Renovation takes a day off a point; and Rapid Funding gives each offer a Rush button, at 150% of the price after every discount, for 2 days fewer. The doubling comes first, then the days taken off, and no build is shorter than a day. The days are fixed at purchase, so a node taken later does not shorten a build under way. Every upgrade costs 10,000 gold at upgrade tier 1, and 20,000 and 40,000 at upgrade tiers 2 and 3, at every difficulty tier. The price follows the upgrade's own tier and never the run's difficulty tier: the project owner, 2026-12-02 (issue #3014), "After I reached t2, city upgrades started costing 30k gold instead of 10k. They're still t1 upgrades though, and should stay at 10k." Until then the price was scaled by the run's difficulty tier, by the same scale as a gold pile (30,000 at tier 2 up to 300,000 at 8).

**It is paid from the balance gold is earned into**: the account's for the character's lethality mode, or a Solo Self-Found character's own. A character holding less than the price is refused and told how much more it needs, and nothing is taken. The city screen shows each upgrade's price on its button, greys one the character cannot afford, and shows the balance beside the slots.

**Every price is a judgement**, ruled by the coordinating session under the owner's delegation of unstated numbers (G4). They are the Tier 1 Gold, Tier 2 Gold and Tier 3 Gold columns of the City Upgrades sheet of `docs/All_Things_Cataclysm.xlsx`, as they stand: no difficulty tier scales them (issue #3014). What they rest on is an estimate -- one upgrade is about 0.7 to 1.4 twelve-floor walks at difficulty tier 1 -- and the gold the owner's walks actually bring is to check it. `docs/DECISIONS.md` records both.

  

**The cleanse is the last resort, from difficulty tier 3, once a run.** Its row reads "Cleanse every player city of half of the dungeons on them excluding Quest and Fallen City dungeons. The cities lose 50% of their remaining defenses and population. Can only purchase once, and will only be available on T3 and above." "T3" is difficulty tier 3, as the design writes the difficulty tiers T1 to T8: the row has no upgrade tier 2 or 3. It may be bought once a run, on any city, and its 6 days of building take a slot on the city that buys it. When it is finished, every city that has not fallen loses half of its dungeons, soonest to resolve first, and half of the defence and population it holds. The Cataclysm's own dungeon is not counted or removed, since it is the run's goal. It costs 40,000 gold at every difficulty tier, a judgement; until issue #3014 it was scaled with the difficulty tier, 240,000 at tier 3. Ruled by the coordinating session on 2026-11-22 (issue #2838).

  

**Three upgrades of the Explorer branch change the dungeons on their city**, since 2027-01-01 in the places of fewer days to beat, more floors and fewer floors: dungeons there wait 3, 6 or 9 days longer before they hit; have 10, 20 or 30% more enemies; and their enemies have 5, 10 or 15% less health. They act from the day they are finished on every dungeon standing there, and stop when the city falls.

  

**A bought upgrade can be raised to tier 2 and then tier 3, in its own slot.** A raise costs the next tier's gold from the City Upgrades sheet, at every difficulty tier (issue #3014), and takes that tier's build days, 12 or 24; the empire tree's build and price nodes, its credit and Rapid Funding's rush act on it as on any build, and it is the city's one build at a time. The upgrade keeps working at its old tier until the raise is finished and works at the new tier from that day. A one-time upgrade fires again at the new tier's full figure when its raise is finished. An upgrade that repairs every N days keeps a repair that was already due, or moves it sooner. A raised maximum replaces the old raise rather than adding to it, and a full city stays full. The cleanse has no tier 2 or 3 and cannot be raised. Ruled by the coordinating session on 2026-11-22 (issue #1265), after looking at how Darkest Dungeon, XCOM 2, Frostpunk and Total War raise a building's level in place.

**Level 2 of an upgrade can be bought from difficulty tier 2, and level 3 from difficulty tier 3.** The city screen says "level" for what this section calls an upgrade's tier ("Raise to level 2", "Already at level 3."), so the word tier is left to the difficulty. The owner's yes of 2026-12-30, with the rule that what a player owns from earlier runs opens with each tier (Empire-Wide Upgrades). One-time upgrades alike. A level that is already built, or being built, keeps working in any tier. The prices stay. Where the price stood, the city screen says "Level 2 opens in tier 2." A run that was being played before that day has every level open until it enters its next tier.

  

## **Empire-Wide Upgrades**

Players accumulate empire upgrade points by defeating dungeons. These points are spent on a permanent empire-wide upgrade tree that persists through all runs — including failed ones. Empire upgrades provide lasting bonuses to city defenses, population, dungeons, and more. This is the primary meta-progression system.

**What the tree changes inside a dungeon, and on a city.** The owner, 2027-01-01, on fourteen nodes that added floors, took floors or put a stash in a dungeon: "consider adding things like increasing the number of enemies on a floor, increasing dungeon power score which would in turn increase the average enemy score and the loot they drop, things like that. Let's be a bit creative here so the passive tree isn't just super repetitive". Since then each of them changes something the player meets:

- **How many enemies a floor holds.** Crowded Halls adds 2% a point and Quality over Quantity takes a quarter; a city's upgrade adds 10, 20 or 30%. Crowded Halls and the city are one sum, and the quarter comes off the result. A floor holds at least half and at most one and a half times what it would. The Hollow's waves and the last boss stay as they are. Horde waves count the same. An outdoor floor takes only what has room.
- **How strong a dungeon is.** Architect of Greed adds 2% of the run's tier a point to the score of every rank, so the dungeon's shown power score, its enemies' strength and their experience rise together.
- **What an enemy is worth.** Quality over Quantity makes each enemy worth 60% more experience and loot, Architect of Greed 3% more loot a point, Lessons of War 3% more experience a point for each modifier the enemy carries. Shares of one kind are added together. Loot is everything an enemy leaves, its gold too.
- **Marked Prey.** One Legendary enemy of each floor is on the map from the start, a pale blue gunsight, and drops 2 more items. When the floor rolled no Legendary, one Elite becomes one, or a Common when there is no Elite. A boss's arena and a Horde have none.
- **Clean Sweep.** When 80% of a floor's enemies are dead, the map shows the rest as small green squares. When none is left the floor drops one item of Superb quality or better, where the last one fell. In a Horde the last wave counts.
- **Surveyor's Map.** The stairs are on the map from the first second. The owner's own idea: "always show where the stairs are or something like that. It is in the explorer tree after all".
- **Double Time.** Each floor left within 90 seconds of arriving gives 10% loot quantity for the rest of the dungeon, to 100%. The arenas of bosses and Hordes do not count, and a break with the game paused does not either.
- **Lords of the Deep.** Every floor but the last has 2% a point to end with a boss at its stairs, which drops what the boss of an Elite dungeon's floor drops. Not in Quest dungeons, Hordes or the Cataclysm boss dungeon.
- **The High Roller.** Every boss is drawn once as it dies: one in three drops nothing, the others everything twice. The Cataclysm Boss's own piece always drops, and a line on the screen says which it was.
- **The Collector's Decree.** Every dungeon carries one more modifier, and the boss its last floor ends with drops twice as many items.
- **Endless Ranks.** An enemy the player or their minions kill has 0.5% a point for each active Cataclysm type, to 30%, to get up again where it fell, one rank higher and at full health, and then pays as that rank. Once only, never a boss, and never one that another rule raised. A Herald rises a Herald. The floor is not cleared while one is about to rise.
- **Architectural Insight.** A dungeon gives 1% loot quantity a point for each finished upgrade of the city it stands on, whatever the upgrade's level.
- **Opportunist.** Clearing a dungeon makes every other dungeon on that city wait 1 day a point longer.

**The population the empire keeps alive scales what a defeated dungeon is
worth.** Keeping cities alive means the population in them survives, and the
more population a player maintains, the more empire upgrade points a dungeon
defeat awards. Losing cities therefore costs more than the cities: it slows the
tree down for every run afterwards. Stated by the project owner on 2026-09-06
and recorded in `docs/DECISIONS.md`.

**That is what defending the empire buys, and it is paid between runs rather
than inside one.** A run is still won by defeating the Cataclysm boss dungeon
and still ends when the capital falls, and neither of those is changed by this
rule. What the surviving population buys is how fast the permanent tree fills,
which is spent on the next run and every run after it. A measurement that covers
a single campaign cannot see that reward at all, so a defensive investment
looking worthless within one run is not evidence that it is worthless.

**The shape, ruled by the project owner on 2026-09-06.** A defeated dungeon
awards the base points for its type multiplied by the share of the empire's
population still living:

> points awarded = base points for the dungeon type × (living population ÷
> total maximum population)

It is **linear** — half the population is half the points, at every level. It
has **no floor and no cap**. It applies to **every dungeon type**, the Cataclysm
boss included. The denominator counts **every city, fallen or not**: it is what
the empire would hold intact, so losing a city moves the fraction down instead
of quietly rebasing it, and a fallen city contributes nothing to the living
total. The empire tree's own Iron Will node already reads the same quantity the
same way, "reduced proportionally as Empire population falls below maximum".

**The multiplier is measured at the instant each dungeon is defeated, not once
at the end of a run, and that is what makes the absence of a floor safe.** The
two halves are one decision. Population starts at maximum and cities fall late,
so a per-defeat award is far kinder than an end-of-run one. Measured over 500
simulated campaigns at difficulty tier 1 with no empire tree and a policy that
abandons cities deliberately, a run keeps **45% of the flat award on average
against 24%** for the end-of-run form, and its **worst case is 9% against 0%**.
Moving the award to the end of a run would therefore remove a floor without
anyone deciding to.

**How much of a floor that is has not been settled, and the figure the ruling
was made on no longer holds.** The ruling of 2026-09-06 was taken on a measured
worst case of 51%, which does not reproduce on the current model — it is 9% at
that condition and 0% at difficulty tier 8 with surge size 8, where some runs
earn nothing from the multiplier at all. The shape above is what the owner ruled
and is what is built. Whether the absence of a floor still follows from it is
reopened by those numbers rather than answered by them, and
`docs/DECISIONS.md` records both the original figures and the re-measurement.

**What the rule still does not fix.** The owner's statement ended "I'm not sure
if there should be anything more than that", so whether keeping cities should
**also** advance the win condition inside a single run is untouched by this and
remains open. The base points per dungeon type are tuning values and are not
fixed here. Issue #1348 carries both, and `docs/DECISIONS.md` records the
research behind the shape — including the three reference games that were not
checked.

**The empire upgrade tree belongs to the account, not to the character.** Every
character on the account shares one tree with every other character in the same
lethality mode. Making another character in a mode already being played costs
that character's levels and gear and nothing else, and the meta-progression
carries over. That is what makes trying a different class cheap enough to be
worth doing — and because the lethality mode and the Solo Self-Found flag are
both locked at character creation, making a new character is the only way to try
either.

**The sharing is scoped to the lethality mode.** Standard characters share one
empire upgrade tree, Hardcore characters share a second, and Heretic characters
share a third. Progress made in one never appears in another, so **a player
moving to a harder mode starts that mode's tree from nothing.** That is the
point: the tree cannot be run up on Standard and then carried into Heretic as a
head start. Trying a different class is cheap; trying a harder mode is not, and
it is not meant to be.

**A seasonal league is a fourth partition, and it resets the tree.** A player
starts a league with a fresh empire upgrade tree in each lethality mode, and a
Solo Self-Found character made in a league has a fresh private tree of its
own. The league's trees are separate from the permanent ones and do not fold
into them when the league ends. Every shipped game surveyed for the lethality
scoping partitions by league or realm first and by mode second, and this
follows them. Decided by the project owner on 2026-08-06, issue #287.

**The points are scoped as well as the tree they are spent on.** An empire
upgrade point earned by a character is earned into that character's lethality
mode, and can only be spent there. There is no single account balance of points
that three trees draw from; there are three balances. Without that, a player
could farm points on Standard and spend them into Heretic, which is exactly the
thing the scope exists to prevent.

**A Solo Self-Found character is the exception. It has its own empire tree,
shared with nothing** — not with the other characters in its lethality mode, and
not with other Solo Self-Found characters. Its points come only from its own
runs, and no other character can spend them or benefit from them. That follows
from what the flag means: a Solo Self-Found character already has no auction
house and no shared stash, and inheriting a mature account's empire tree would be
the largest handout of the three. A player running Solo Self-Found is starting
the whole game over, which is the point of the flag.

**A tree is never destroyed by anything that happens in play, in any mode,
including Solo Self-Found.** A failed run keeps it, a death keeps it, and being
consumed by Worn Residue keeps it: section II states under Ending a Run that a
run ending costs the run and not the character. That matters for Solo Self-Found
in a way it does not for the others, because a Solo Self-Found character is the
only owner of its tree, so it is the only case where the question can arise at
all.

**The one thing that destroys a tree is the player deleting the character that
owns it, and only under Solo Self-Found.** Deleting an ordinary character leaves
its lethality mode's tree untouched, because that tree belongs to the account and
never belonged to the character. **Deleting a Solo Self-Found character takes its
private tree with it**: there is no account holding it and no successor that
inherits it. **Every Solo Self-Found character starts its tree from nothing,
always**, whether an earlier one is still being played or was deleted. Section II
states the rule in full under Deleting a Character.

**Why the tree survives everything else.** Nothing that happens in play destroys
empire upgrade points. A failed run keeps them, a death keeps them, and the whole
meta-progression system is built on the promise that a run is never wasted.
Destroying the tree on a failed run would make failure the one thing in the game
that costs meta-progression, and under Solo Self-Found it would fall on the
harshest flag and on the tree that took longest to build. It would also make the
tree worth less the more of it a player has, which inverts the reason to invest
in it at all. Deletion is different in kind: the player chooses it, from outside
a run, knowing what is in the tree.

**So an account holds three shared trees per population, plus one for every Solo
Self-Found character.** A player who plays only online, or only offline, has
three; a player who plays both has six, because offline and online characters
share nothing with each other either. **That is at most 30 trees on an account**:
six shared ones, and at most 24 private ones, because an account holds 24
characters in total. Each tree persists across every run and
every character that feeds it, exactly as before. The scope narrows which
characters share a tree; it does not shorten how long a tree lasts.

**The tree can be respecced, at a cost in days.** The Trainer at the capital
moves empire upgrade points as well as class passive skill points, and like every
other capital service it is paid for in days rather than gold. How many days is a
tuning value and is not fixed here. A respec moves an allocation inside one tree;
it is not a route between trees, because the points are scoped to the lethality
mode that earned them and moving where they sit does not change which mode that
was.

**One respec is free for every tree that existed on 2026-12-30.** The project
owner moved seven nodes of the tree that day, so every account's tree and every
Solo Self-Found character's own tree saved before it has one respec that passes
no day. It is used before a paid one, and while it is there the button reads
"Respec: free". A new account and a new character have none. **And one again for
every tree saved before 2027-01-01**, when fourteen nodes got other effects: the
points stay in them and work as the nodes work now, and whoever wants them
elsewhere takes them back for nothing. An unused one of 2026-12-30 stays the one.

**A node of the tree works only once the run has reached the tier of its
circle.** The tree is drawn in four rings, labelled TIER 1 to TIER 4 from the
centre outwards, and a run has an open tier: its difficulty tier, at most 4. A
node in a ring beyond the open tier sleeps. It keeps its points and does
nothing until the run that reaches its tier, and a node that counts the points
of a branch counts the waking ones only. The four milestones at the centre
follow their text, "as you enter Tier 1" to "Tier 4", and the four branch
capstones are of tier 4. The project owner, 2026-12-30, of a character played
with a full tree: "it's way too easy. I think I got to t3 by level 18 with no
issues and had ridiculous gear." A full tree handed to a new character made the
first tiers trivial; now the tree opens as the run climbs, and a first run and a
hundredth meet tier 1 with the same ring.

**Buying is not changed by it.** A sleeping node can be bought, a line's
requirement counts every point, and the milestones open at 25, 50, 100 and 200
points spent, asleep or not. The screen says what a point would buy before it is
spent: a sleeping node's mark is drawn faint, and its tool tip and its
description end "Works from tier 3. This run is in tier 1." The whole tree's
line says how many points were spent and how many work now, and a branch's line
does while some of its points sleep. Without a run, at
the front end, the tree is read as in tier 1.

**A run saved before 2026-12-30 keeps the whole tree open until it is won.**
The character being played does not lose what it was built on in the middle of a
tier. The run after the win opens with its tier, as every new run does; the run
after a loss replays the same tier with what was open. A practice fight opens
what the character's campaign run opens, whatever tier the practised boss has:
it is fought with the character as it stands in its campaign.

**The strongest crafting nodes and Tax Collection stand further out since that
day.** Tool Maintenance, Limited Knowledge, Architectural Synergy and Tax
Collection are in the third ring and Apprentice Smith in the second; Heat
Shielding and Forge Upgrades took the places near the centre that Tool
Maintenance and Apprentice Smith left. `docs/DECISIONS.md` has each node's
lines.

**A city keeps its share of its maximum when the tree moves the maximum.** The
project owner, 2026-11-23, verbatim: "When increasing city defenses through the
empire tree, it actually lowers the total % each city is at. It should maintain
the % they were at before buying the upgrades." A point bought, an option chosen
or a respec puts every standing city at the share of its new maximum defence and
maximum population that it held of the old: an Outpost at 80% of 1,000 defence
holds 80% of 1,050 after a point of Foundation, and 80% of 1,000 again after a
respec. The same holds when a node's own condition moves the maximum later --
The Royal Engineer's Blessing as cities gain, lose or regain a defensive
upgrade, and Enduring Foundations on the day a city upgrade has been held ten
days. A city upgrade that raises its own city's maximum is unchanged: it adds
what the maximum rose by, which never lowers the share. A run that is loaded is
not rescaled: its cities were saved holding what they held. Issue #2859;
`docs/DECISIONS.md` has the judgements.

**The four tier-milestone capstones belong to the tree, not to the character.**
`Empire_Development_Tree_Final.json` holds four decision capstones — Foundations
of the Empire at 25 points, Edicts of Power at 50, The Imperial Vanguard at 100
and The Imperial Zenith at 200 — and each is one choice from three. They are
allocations in the tree and the tree belongs to the lethality mode, so **the
second character in a mode inherits all four choices already made** and never
faces the decisions. It can change them by respeccing, at the same cost in days
any other character pays.

**That is intended rather than an oversight.** A capstone chosen at 25 points
says what the empire is for, not what one character is for, so it belongs at the
same level as the rest of the tree. Inheriting it is the same benefit as
inheriting everything else in the tree, which is the whole reason trying a
different class is cheap. Respec is what stops it being permanent: the first
character in a mode fixes a starting position for the ones that follow, not a
life sentence. Without respec it would be a life sentence, which is why the two
questions were answered together.

**Nine nodes whose text left a rule or a figure open were ruled on 2026-11-21.** All nine are built: Imperial
Prowess in the empire tree's slice 8, Scaffolding, Rapid Renovation and Rapid Funding with city upgrade build times
(issue #2832), and the last five in slice 9 (2026-11-22, with the coordinating session's readings V1 to V20).
`docs/DECISIONS.md` has each ruling in full.

- **Imperial Prowess** (The Imperial Zenith) gives one more option from the earlier tier milestones, any the player did
  not pick there. The owner ruled it.
- **Scaffolding, Rapid Renovation and Rapid Funding** act on city upgrade build times, which the owner ruled into being
  the same day (the City Upgrades section). Scaffolding halves the price and doubles the days; Rapid Renovation takes
  a day off a point; Rapid Funding rushes an upgrade 2 days for 150% of its price; none goes below 1 day.
- **Bribery** is a map action that resets one dungeon's resolution timer for 20,000 gold at difficulty tier 1, once per
  surge: a Bribe button beside each dungeon's Walk button on the city screen.
- **Economic Bailout** pays 50,000, 100,000 or 150,000 gold at tier 1 automatically when an Outpost, a Bulwark or a
  Sanctuary reaches 0 defence, once per city per run. The city keeps half its maximum defence; the Pillar cannot be
  saved this way.
- **Reinvestment** is capped at 30%. The gold it counts is counted across runs, on the account or on a Solo
  Self-Found character, from the build that added it.
- **Civic Pride** makes each of the four population restores 5% larger a point: a retake, The Mason's Guild, and the two
  city upgrades that restore population. The design has no other population growth.
- **Scout Parties'** bonus dungeon is an extra dungeon on the same city that threatens nothing, costs days to walk, adds
  no floor to the Cataclysm boss dungeon and does not roll the chance again.

The last five were ruled by the coordinating session under the owner's delegation; every figure is a judgement or
derived, as `docs/DECISIONS.md` labels it.

**The partition is storage, not content.** There is one node graph,
`Empire_Development_Tree_Final.json`, and every tree allocates the same nodes at
the same values. Heretic does not get a tree tuned for Heretic.

**Nothing crosses the boundary, because no character can.** The lethality mode is
locked at character creation and never changes, in either direction, and dying
does not change it. So a character stays in one partition for its whole life:
there is no migration, no conversion on death, and no transfer.

**The boundary covers everything the account shares, not the tree alone.** The
shared stash and the auction house are partitioned by lethality mode exactly as
the tree is: three stashes and three markets, with nothing passing between them.
So gear and crafting materials cannot reach a Heretic character from a Standard
one, because there is no shared container both can open and no market both can
trade in. The rule generalises: **anything the account shares between characters
is held once per lethality mode, never once for the account.** Anything a
character holds by itself needs no rule, because a character never changes mode.

**And once per population as well.** Offline and online characters never share
any of it either, so the full key is the population together with the lethality
mode: up to six of everything the account shares, for a player who plays both.
That partition holds for the same reason this one does — the population is fixed
at character creation and never changes — and it exists for a different reason,
which section II states: an offline save is a local file that can be edited, and
a container both populations could open would carry an edited item into the
auction house and the ladder.

**Gold is one of the things the account shares**, so it is held once per
lethality mode like the rest. Three balances, and nothing moves between them; a
Standard character cannot fund a Heretic one. The Storage section states it in
full alongside the stash, because the two are the same rule applied twice.

That is what the genre does. Path of Exile, Diablo III, Diablo IV, Last Epoch and
Grim Dawn each partition the stash on the same axis as their meta-progression,
and none of them partitions the two on different axes. Diablo IV and Last Epoch
partition gold on that axis as well. `docs/DECISIONS.md` records the survey and
the cost in auction house liquidity.

  

## **Capital Services**

The capital houses all NPC services. All services cost time, reinforcing the time pressure.

| NPC | Service |
| :-: | :-: |
| Enchanter | Adds or modifies enchantments on gear |
| Smith (Cataclysmic Forge) | Crafting, upgrading gear, Forge interactions |
| Jeweler | Combines and sockets gems |
| Auction House | Buy and sell items. One market per lethality mode, and offline characters have none at all (disabled in SSF) |
| Trainer | Respec class passive skill points, respec attribute points, and respec the empire upgrade tree. Each costs days. |
| Side Quests | Random missions for crafting materials, gear, and gold |
| Stash | Shared storage. One stash per lethality mode per population, offline and online never sharing one. A Solo Self-Found character opens a private one of its own instead |
| Merchant | Buys a carried piece of gear for gold, sells a stock of unknown pieces one tier above the last walk, and sells back recent sales. Costs no day |

**The merchant buys a carried piece of gear for gold, and a sale costs no day**, the one service that does not cost time, by the owner's choice of 2026-11-22 ("No days"). A piece sells for 100 gold for each tier of each affix (a tier 7 affix adds 700), 500 for each enchantment and 200 for each upgrade level, at least 1 gold, and the same at every difficulty tier: a Cataclysmic +10 with four tier 7 affixes sells for 6,800. The owner's ruling of 2026-12-17, which replaced a price counted in the tier's gold piles by rarity. A worn piece is not sold; take it off first. Until the capital is built, the merchant's screen opens from the empire map's "Merchant" button, under the Forge's. Issue #48; `DECISIONS.md` carries the rulings.

**The merchant also sells, and sells back.** Its screen has three tabs, Sell, Buy and Buy back, and trades only on Shift + left click; a plain click chooses a piece and trades nothing (the owner, 2026-12-17: "It's easy to accidentally click something"). **Buy** offers 14 pieces, one for each of the ten armour and jewellery slots and four weapons of different types, each rolled as an ordinary drop with no magic find **one difficulty tier above the walk that ended**, at most tier 8. The stock is rolled again when each walk ends, won or lost; a character with no stock yet gets one at one above its own difficulty tier. A piece shows its base, its slot and "rarity unknown" until it is bought, beside the stock's tier and that tier's rarity chances. Every piece of a stock costs the same, three times the tier's mean sell value rounded to 50: 650, 850, 1,050, 1,200, 1,350, 1,500, 1,650 and 1,750 gold at tiers 1 to 8. Each piece can be bought once. **Buy back** keeps the 12 most recent sales, newest first, at exactly the price each sold for; a 13th removes the oldest, and the list is emptied when the next walk begins. The stock, its seed and the list are saved with the character. No trade costs a day; each is refused during a walk, with a full bag, or with too little gold. Crafting slice 5; `DECISIONS.md` carries the research and the rulings.

**Each of the three respecs gives every point back and costs 5, 10 or 15 days**: the days a death costs in the run's lethality mode, Standard, Hardcore or Heretic. The class passives and the attribute points are respecced apart, each for its own days. Each takes two presses on the same day of the run, is refused during a walk, with nothing spent and with no run, and is saved with the days it cost. A class passive respec takes back every point in every tree and every capstone choice, which frees the choice of class. **It is refused while the character holds two two-handed weapons and the bag is full**, because without the passive points it may hold only one, and the second must go to the bag; the screen names the weapon to make room for. Until the capital is built, each is a Respec button on the screen that spends its points: the class tree, the character sheet and the empire upgrade tree. Decided 2026-12-21; `DECISIONS.md` carries the rulings.

**A service that costs days says what they will do before they are spent, and what they did after.** The days pass through the run's own day loop, so a dungeon whose timer runs out inside them resolves and hits its city exactly as it would during a walk. So before the press that spends them, the service names every dungeon whose timer runs out within those days, the city it would hit and the day; and after it, what the days did: the dungeons resolved, the cities hit and by how much, the cities fallen, and any surge, in the same words the capital uses for a walk's days away. Nothing is added when nothing would happen, or nothing did. Built for the forge's crafts and the three respecs, the services that cost days today. The owner's ruling of 2026-11-22 on issue #2857, after a playtest in which 45 days spent at the forge resolved six dungeons with nothing saying so, and their absence read as if clearing another dungeon had taken them.

  

## **Storage**

**There are two containers and they are different things.** A character's
inventory is carried, belongs to that character alone, and goes into a dungeon
with it. The stash sits at the capital, belongs to the account, and never enters
a dungeon. **A character has no private stash, unless it is Solo Self-Found.**
Everything an ordinary character stores is either in its own inventory or in the
shared one. A Solo Self-Found character is the single exception, and the stash it
opens is its own rather than the account's.

**The carried inventory is 240 cells, twelve rows of twenty, and nothing increases
it.** Since 2026-12-31 a piece takes the cells of its base: a ring 1, a helm 2 by 2,
a chest piece 2 by 3, a staff 1 by 6, a greatsword 2 by 6. The project owner asked
for it: "make items takes up a different number of grids". `docs/Inventory_Screen_Design.md`
has the table. A piece always lies upright and is never turned on its side, and the
player moves it by hand or presses the sort button. **The stash counts pieces
instead: there one item takes one slot whatever it is.**

**Since 2026-11-22 the bag is for gear, and crafting materials and gems are
carried in two tabs of their own.** The project owner: "I think we need to add tabs
to the inventory. One for crafting materials and one for gems. Otherwise you wont be
able to carry any loot", and then, of their shape, "One cell per kind, no limit
(Recommended)". The materials tab shows every crafting material, by tier, with how
many are carried; the gems tab shows each stack of a gem at a rarity that is carried.
Neither fills and neither refuses a pickup, so a material or a gem never takes a cell
of the bag. Diablo IV's Materials and Socketables tabs work this way. Issue #2849.
**The pressure described below is therefore a pressure on gear**: what fills the
bag partway down a dungeon is pieces of gear, and a full bag still leaves gear on the
floor.

  

**Crafting materials stack, and every material of one kind takes one place in its tab however many are held.** Decided by the project owner on 2026-08-19: "all crafting materials stack". A material is a quantity of an interchangeable thing rather than a piece with its own rolls, so two of them are not two objects the way two swords are, and a stack has no stated ceiling. That is what every game in the genre does with its currency and crafting items, and it is what stops eighteen material kinds from filling the bag before any gear is picked up.

  

**Gear does not stack, and cannot.** Two items of the same base carry different affixes, upgrade levels, sockets and residue, so there is no sense in which they are the same thing. No
empire upgrade node grants slots, no affix grants slots, and no city upgrade
grants slots. A character carries the same 240 cells on its first dungeon and its last.

**Why nothing increases it.** Diablo IV fixes its inventory at 33 slots and says
why: "To avoid interrupting gameplay with pockets of inventory management, we're
not planning to bring back different-sized items." Path of Exile and Last Epoch
also never grow the carried inventory. A scaling source would also weaken a
pressure this design created on purpose — a dungeon floor costs a day to begin
with, so a dungeon is a long way from anywhere to put things down, and how much
can be carried is part of how deep it is worth going.

**240 cells hold about 48 pieces as they drop**, which is what the bag held from
2026-08-05 to 2026-12-31, when each piece took one of 48 slots. 48 rather than Diablo
IV's 33 because that game's dungeons are minutes long with a free town portal at the
end of them, and here a dungeon is many floors at a day each. Diablo III used 60. The
number is a tuning value; the rule is that it does not change.

**A bag saved before the pieces had sizes loses nothing.** Its pieces are laid out
largest first. One that does not fit stands in a row under the bag, where it can be
worn, sold, dropped or put into the bag, and no new gear is picked up while one stands
there.

**When the inventory fills partway down a dungeon, the player cannot leave.**
There is no town portal and no way out except clearing the dungeon or dying. So a
full inventory is a choice about what to leave behind: an item that will not fit
stays on the floor, and the player decides what is worth its cells. That pressure is
the point, and it is what makes depth cost something beyond time.

**No Stash stands in a dungeon**, and no node of the empire upgrade tree puts one
there, since 2027-01-01. A dungeon has 5 to 15 floors and needs none.

**Supply Caches is a different thing and is not an answer to a full inventory.**
That basic node gives each floor a chance to contain a loot chest, which adds
items to carry rather than somewhere to put them.

**The stash is shared between characters, once per lethality mode.** Standard
characters open one stash, Hardcore characters a second and Heretic characters a
third, with nothing passing between them. That is the general rule stated in the
Empire-Wide Upgrades section: anything the account shares between characters is
held once per lethality mode.

**A Solo Self-Found character opens a private stash instead of a shared one**,
the same 600 slots in the same six tabs, shared with no other character at all —
not with the others in its lethality mode, and not with another Solo Self-Found
character. It is the same rule its empire upgrade tree follows and for the same
reason: the mode's promise is that nothing reaches this character from anywhere
else, and a container two characters can both open breaks that promise however
few characters they are. The stash itself is not the thing the mode is strict
about.

**That private stash lives in the character's own record**, not in an account
record, so a Solo Self-Found character still touches no account record at all and
its save file stays self-contained. `docs/Save_System_Design.md` carries the
storage table.

**Offline and online characters never open the same stash**, whatever their
lethality mode, so a player who plays both has up to six *shared* stashes rather
than three, plus one more for every Solo Self-Found character they have. Those
private ones are outside the count because they are not shared: the rule is that
anything the account shares between characters is held once per population per
lethality mode, and a private stash is shared with nobody. This is the partition
that protects the auction house: an offline save is
a local file that can be edited, and a stash both populations could reach would
carry an edited item into the market. Gold is partitioned the same way, for the
same reason.

**Size: 600 slots, as six tabs of 100.** Every tab is the same 10 by 10 grid, and
one item takes one slot whatever it is. The tabs can be renamed and colour-coded
and nothing else about them differs; they are one container divided for the
player's convenience, not six containers with rules of their own.

**The stash does not grow and there is nothing to buy.** All six tabs are open
from the first character in that lethality mode. No empire upgrade node grants
stash space, no gold price expands it, and the monetisation section already rules
out the third possibility: "no stash or storage fees of any kind". A player's
storage is the same on their first day in a mode as on their last.

**It holds items: gear, gems and crafting materials.** It does not hold gold,
because gold is a balance rather than an item and is not stored anywhere.

**Gold is held by the account, once per lethality mode**, exactly as the stash
is. Every Standard character spends from one balance, every Hardcore character
from a second and every Heretic character from a third, and nothing moves between
them. A Solo Self-Found character is the exception again: its gold is its own and
is shared with nothing, for the same reason its empire tree and its lack of a
stash are.

**A run can use only so much gold of earlier runs: 50,000 in difficulty tier 1,
150,000 in tier 2, 400,000 in tier 3, and all of it from tier 4.** The owner's
yes of 2026-12-30: "if I play on a character with my gold and full empire tree...
it's way too easy." The limit is one total over a character's climb and not per
tier, so a character that used 50,000 in tier 1 can use 100,000 more in tier 2,
and a lost run gives no new limit. Everything the character earns is its own,
in every tier after as well, and can always be used; a payment takes that gold
first. So the gold that can be used is the character's own gold plus what the
limit leaves, and never more than the balance.

**Gold that cannot be used does not count either.** Every price is checked
against the gold that can be used, and so is every effect that counts gold held:
Venture Capital, Imperial Reserve, The Gilded Path, Wealth Interest and Treasury
Guard. A screen that shows gold shows the gold that can be used. While some is
closed, the city screen, the empire map, the forge and the merchant say under it
"1,179,083 more from earlier runs opens in higher tiers."; the inventory's
header has one line and shows the usable gold only. Nothing is taken away: the
closed gold stays in the balance and opens as the run enters higher tiers. A
Solo Self-Found character's own balance follows the same rule, and since it is
shared with nothing all of it is the character's own: none of it is ever
closed, the gold such a character saved before that day included. A run that
was being played before that day can use all its gold until it enters its next
tier.

**Why the account rather than the character.** The Empire-Wide Upgrades section
already says that making another character in a mode already being played "costs
that character's levels and gear and nothing else". Gold held per character would
be a third thing lost, and that sentence would be false. It is also what the
general partition rule was written to cover: anything the account shares between
characters is held once per lethality mode, and gold is one of those things.

**The auction house lists from the stash, not from the carried inventory.** That
is why one market and one stash exist per lethality mode: a market can only offer
what the stash it draws from can hold.

**It is no longer why Solo Self-Found has no market**, and that argument was
rewritten rather than quietly left standing. It used to run: the market lists
from the stash, a Solo Self-Found character has no stash, so it can have no
market. The first half is still true and the second is not. Such a character now
has a stash, and still has no market, because the mode's promise is that nothing
reaches it from another player — which is a statement about trading and not about
storage. **The market follows from the promise directly; it never needed the
storage argument.** The old reasoning only ever looked stronger than it was
because both facts happened to be true at once.

**Why fixed rather than earned or bought.** 600 slots is close to what Path of
Exile 2 gives for free, which is four tabs of 144. Diablo IV starts at 50 and
sells more for gold; Last Epoch sells up to 200 tabs for gold. Selling tabs for
gold is the common answer and was not taken here, because when the stash was
decided this design had no other gold sink written down and pricing the first one
in isolation would be a guess with nothing to calibrate against. City upgrades
became that first gold sink in issue #2742's second slice (City Upgrades, above).
`docs/DECISIONS.md` records the sources and the case for revisiting it. It rested on a second reason as well until issue
#306 removed it: gold is now settled as an account balance held once per
lethality mode, so a gold price would have a clear owner to charge.

**600 is a tuning value.** The rule is that storage is fixed, free and shared per
lethality mode; the number is an anchor to the nearest comparable game and should
move once there is real play to measure it against.

  

# **X. Enemy System**

## **Enemy Stat Blocks**

Enemy Score is a power rating. It says what an encounter is worth, not how much health the enemy has, how hard it hits, how often, or what it resists. Those come from two layers that own different things.

  

| Layer | What it sets |
| :-: | :-- |
| Rarity | Magnitude only: health, damage, armor, energy shield |
| Archetype | Everything else: attack interval, critical strike chance and multiplier, movement speed, evasion, energy shield as a fraction of health, resistances, and how big this kind of creature is relative to average |

  

**Rarity scales magnitude and nothing else.** A Legendary Imp is a bigger Imp. It does not start critting more often, resisting more, or moving differently, because none of those describe how large something is. Per step of rarity above Common, health is multiplied by 1.85, damage by 1.40 and armor by 1.35.

  

**Health grows faster than damage.** Across the six rarities a Cataclysm Boss ends up with roughly 23 times a Common enemy's health and hits about 6 times as hard. Growing both together would produce something both unkillable and instantly lethal, which is a wall rather than a fight.

  

**Those two figures are not the per-step multipliers raised to the fifth power**, and reading them that way is how the damage multiplier above went stale. Every enemy's statistic is a share of an archetype average with a floor under it, so the ratio between the top and bottom of the ladder is not the step multiplier compounded five times. Measured from `sim/cataclysm_sim/enemy_stats.py` at difficulty tier 8: health 23.6 times, damage 5.86 times, armour 4.89 times. `tools/tests/test_rarity_scaling_matches_the_model.py` recomputes all of it rather than trusting either the constants or this paragraph.

  

### **How Long a Geared Character Survives**

Enemy damage is the one enemy figure fitted to the player rather than set on its own terms. It has to be: it only means something against what a character can survive, and a geared character's mitigation is four layers deep and they multiply.

  

A reference character at difficulty tier 8 — a level 100 Ravager spending every affix slot, half on staying alive and half on killing things — reaches these:

  

| Layer | What it removes |
| :-- | :-: |
| Armor, 12,550 points against the tier 8 curve | 66.2% |
| Resistance, at the cap | 70.0% |
| Block chance 98%, removing half a hit each time | 49.0% on average |
| Damage reduction | 42.95% |
| **All four together** | **97.05%** |

  

So a hit lands for about **3%** of itself, 2.95%.

**The reference character was re-fitted on 2026-11-25** with the whole-number affix ranges (issue #2883): block chance rolls on two kinds of piece, damage reduction on one, and four all-resistance affixes cap all eight resistances. By the owner's ruling on issue #2884 (2026-11-24, "A middle build (Recommended)"), the 13 suffix places that freed are left empty. It was 7,299 armour, 28% block and 23.95% damage reduction, stopping 90.8%, and a hit landed for about a tenth of itself. Every creature's damage was raised by the same ruling (1.84 times at tier 2 to 5.73 times at tier 8), so the table below is unchanged. Any enemy damage figure chosen without reference to that is chosen against nothing, which is what happened before: an average Common enemy needed 176 hits to kill that character.

  

**What the enemies do to it now**

  

| Enemy at tier 8 | Hits to kill it | Seconds |
| :-- | :-: | :-: |
| Common Imp | 275 | 247.5 |
| Common Hellhound | 120 | 132.0 |
| Elite Succubus | 133 | 133.0 |
| Elite Brute | 49 | 58.8 |
| Legendary Corrupted Sentinel | 225 | 225.0 |
| Herald Abyssal Warden | 43 | 103.2 |
| Cataclysm Boss Gatekeeper | 286 | 858.0 |

**Since 2026-12-21 this table is a result of the tier 2-scaled curve, not its target.** Tiers 3 to 8 were scaled from
the owner's measured tier 2 play (section IX), and the design's reference character is far stronger at tier 8 than the
owner's character carried there; until then the table was the target, and read 60, 26, 29, 11, 25, 5 and 2 hits. On
2026-12-30 the owner's play of tiers 3 and 4 raised that curve (section IX); it read 770, 336, 371, 137, 629, 120 and 1450
hits until then.
The hits are what `damage.hits_to_kill` in `sim/cataclysm_sim/damage.py` gives for one of that enemy's average hits against
the reference character at tier 8, each enemy at the rarity it is normally met at, as the game builds it
(`enemy_stats.strength_on_floor`) on the last floor of a 50-floor tier 8 Cataclysm dungeon rolled on an Outpost, and
the Gatekeeper on the Pillar with its arena's damage multiple; the seconds are those hits, rounded
up, times the enemy's attack interval. `tools/tests/test_the_geared_character_figures_match_the_model.py` recomputes
both tables and the pack figures below, so a change to the model fails there rather than leaving this section wrong.

  

**A single Common enemy is not the threat. A pack is.** One Imp takes 247.5 seconds to kill a geared character; ten take 24.8 seconds and twenty take 12.4. That is what makes the design's own description of the Imp — weak individually, overwhelming in packs — a mechanical fact rather than flavour.

  

**A geared character is never one-shot by a plain hit.** Nothing in the table above kills in a single hit. A character who arrives unequipped can be: the Gatekeeper's arena hit at tier 8 averages 2,415 before defences, and a Ravager at level 100 with no gear and no attribute points has 2,110 health. That is what the design intended; between 2026-12-21 and 2026-12-30 that hit averaged 475 and did not kill one.

**Below tier 8 a Cataclysm Boss's plain hit is cut, and its big attacks can still kill from full health.** The project owner, 2026-12-12, chose "No cap, readable attacks" after the Death boss and the Warlord each killed a tier 2 character from full health: no blow is capped, every attack above a plain hit is warned for at least 1.1 seconds and drawn on the ground, and the Cataclysm Boss rung's damage is multiplied by 0.82 at tier 2, rising by 0.03 a tier to 1.00 at tier 8 (`UCataclysmEnemyScore::CataclysmBossDamageCutByTier`, the simulation's `enemy_stats.CATACLYSM_BOSS_DAMAGE_CUT_BY_TIER`). The tier 2 figure is a prototype, fitted to one character: a plain Cataclysm Boss hit landed about 61% of the owner's level 24 character's health and now lands about half. The table above is at tier 8, where the cut is 1.00. `docs/DECISIONS.md`, 2026-12-12, has the measurement.

  

**The archetype decides everything about how a creature behaves.** The Imp is fast at every rarity. The Corrupted Sentinel walks slowly toward the player at every rarity and plants to fire. The Brute is heavily armored even as a Common enemy, which is why armor is not forced to zero at Common; an archetype with no armor simply has none.

  

**Only some archetypes have an energy shield**, on the same principle as the classes: it is given where it thematically fits. Among the vertical slice enemies the Succubus and the Corrupted Sentinel have one and the rest do not.

  

**Enemy evasion is answered by area damage.** Evasion avoids direct attacks only, so an evasive enemy is a reason to bring area damage rather than a flat reduction in the player's output.

  

**An enemy has one resistance, applied to all incoming damage.** Not eight figures, one per damage type.

  

The reason is that player damage is **adaptive**: a weapon deals one damage number rather than eight separate pools, because a weapon carrying eight damage types would be unworkable to calculate. Once player damage adapts, a per-type enemy profile stops changing any outcome, so it would be authoring work that buys nothing.

  

**The player still has all eight resistances defensively.** That is unchanged and unrelated. Eight Cataclysms attack the player, so the player needs eight. It is only the enemy side that collapses to one figure.

  

| Enemy | Resistance | Why |
| :-- | :-: | :-- |
| Imp | 0% | Swarm fodder should die to whatever the player has |
| Hellhound | 10% | A beast, relying on speed rather than soaking hits |
| Succubus | 10% | Little of its own; the energy shield is what keeps it alive |
| Brute | 15% | Thick hide on top of its armor, which is its main defence |
| Corrupted Sentinel | 20% | A construct rather than a living thing, and it cannot retreat |
| Lich | 25% | Already dead; the approved design's figure, between the Sentinel's and the Gatekeeper's |
| Abyssal Warden | 35% | The design describes this one, and only this one, as having high damage resistance |
| Gatekeeper | 30% | High, but its real threat is its phases |

  

**An enemy still has a damage type of its own**, which is its Cataclysm's. That is what decides which of the player's eight resistances applies when it hits them.

  

**Only enemy damage carries a damage type. Player damage does not, and that is deliberate.** A player has eight resistances because eight Cataclysms attack them, so an enemy's hit has to say which one applies. An enemy resists everything equally, so a player's hit has nothing to choose between and says nothing.

  

**An enemy does not have the eight resistances at all.** It has a single all-damage resistance instead, met by a hit of any type including an untyped one. The two are not interchangeable: one figure written into eight typed slots is met by nothing once player damage stops naming a type, because there is no slot to select.

  

| | How it resists | How its damage is typed |
| :-- | :-- | :-- |
| Enemy | one all-damage figure, and no typed resistances | as its Cataclysm's damage type |
| Player | eight typed figures, and no all-damage one | not typed at all |

  

**Enemy resistance is what the player's resistance penetration works on.** Against an Abyssal Warden at 35%, a player with no penetration lands 65% of a hit and one with 20 penetration lands 85%. Penetration beyond an enemy's resistance grants no bonus, so over-stacking it does not become a damage multiplier against the enemies that need it least.

  

**Penetration cannot take a resistance below zero, and cannot deepen one that is already there.** Resistance below zero means taking extra damage, and several enchantments inflict exactly that, so a target sitting at -25% still takes 125% of a hit. What penetration may not do is produce that state itself. It removes resistance and stops when there is none left to remove.

  

**Those two percentages describe the resistance layer alone, and not what reaches the creature.** Resistance is one layer of several and a hit passes through all of them, multiplying. The Abyssal Warden also carries 5,954 armor at tier 8, which removes a further 48.2%, so 33.7% of an unpenetrated hit actually reaches it rather than 65%. Killing it in 30 swings needs 7,584 damage a swing, where counting resistance alone said 3,929. The full order is in the Damage Calculation section: evasion, block, armor, resistance, flat damage reduction, energy shield, health. **An enemy has four of those layers and not six: evasion, armor, resistance and the energy shield.** Block chance and flat damage reduction belong to the player alone, and that is a decision rather than work not yet done.

**Why an enemy does not get the other two.** An enemy carries one untyped resistance rather than eight typed ones, so the resistance step already multiplies every hit it takes by one minus that figure. A flat damage reduction step would do the same arithmetic again with one difference: the player's penetration cuts into resistance and cuts into nothing else, so the second copy would be the same mitigation with the counterplay removed. Where a creature should stop more, it is given more resistance or a larger share of armor, which are the same arithmetic with an answer attached. Block is a different objection: a block applies to area damage, and area damage is the answer this design names for enemy evasion, so an enemy block chance would be the only enemy layer a player has no way to reduce. Block is also a shield's stat here, and no creature in the vertical slice carries a shield.

**Where a creature stops more only sometimes, that is a modifier.** The Enemy Modifiers sheet carries five that reduce damage taken. Three of them are conditional, and each names something the player can do about it: Shield Wall takes less only from projectiles (the wording the owner accepted on 2026-11-24; it said "from the front" until then), so the answer is any other kind of attack; Phalanx takes less only for each ally beside it, so the answer is to pull the pack apart or hit them all at once; and Divine Aegis takes less only below half health, so the answer is to land the heaviest blows before it falls to half. The other two are not conditional: Battle Scarred's extra resistance and Armored Juggernaut's extra armour hold for the creature's whole life, and nothing the player does takes them away. That is where this design puts the layer, and it is where Path of Exile puts monster damage reduction too.

  

**No enemy stops more of a hit than a geared player does.** That is the ceiling on an enemy's defensive layers taken together, and the figure is one the design already had rather than a new one: the reference character in *How Long a Geared Character Survives* stops 97.05% of what is thrown at them. The ceiling is **89%**, below it. It was set as the whole percent below the 89.9% the character stopped then, and kept when a stronger damage reduction affix raised that to 90.8% on 2026-09-04. **Its rule since 2026-11-25 is: below what the reference character stops, and 89%.** The re-fit for the whole-number affix ranges raised the character to 97.05%, and the owner ruled on issue #2884 (2026-11-24) to keep the ceiling at 89% and restate its rule rather than raise it to follow the character.

  

**It is a ceiling on what a creature could ever stop, not on what it stops today.** An enemy's armor is a share of its Power Score, and a score has no maximum — a deeper floor, a higher tier and every dungeon modifier all add to it. So the ceiling is checked with armor at its own 75% cap, which is the most armor can ever be worth. Under that reading the Abyssal Warden, the hardest creature in the vertical slice, could reach **83.75%**; what it actually stops at Herald rarity on tier 8 is 66.3%. An archetype that gets no armor at all is read with none: the Imp's ceiling is its 25% evasion.

  

**The ceiling binds before the per-layer caps do, and that is the point of it.** A creature at 60% resistance with armor stops 90% of a hit with every individual figure legal — 60 is under the resistance cap, and no rule limits armor per creature. Nothing that inspects one field at a time can see that, which is why the rule is written about the combination.

  

**Two consequences worth stating.** An archetype that carries any armor at all is capped at **56% resistance** rather than the 70% the caps table allows, because the rest of the room is spent on armor; one with no armor keeps the whole cap. The highest in the vertical slice is the Abyssal Warden's 35%, so nothing is near it. And it is what settled the question of giving enemies the two layers only the player has. An Abyssal Warden with 25% block and 30% flat reduction reaches 90.05% and breaches the ceiling. The layers multiply, so the room is smaller than it looks: the Warden already stops 83.75% at most, leaving 5.25 points, which it crosses at about 7.7% of combined extra mitigation. That was one of the reasons the answer was no; the others are above.

  

**Enemies carry no Penetration stat.** Overwhelm, in section IV, already reduces the player's mitigation in proportion to the Power Score gap, and rarity already raises Enemy Score. Giving enemies a penetration value as well would be the same mechanic written twice.

  

## **Attack Telegraphs**

Sections III and IV both say the player must read and dodge telegraphed enemy attacks. This section says what a telegraph is, how long it lasts, and which attacks get one.

  

### **A telegraph is a wind-up on a shape the game already has**

  

There is no separate telegraph shape vocabulary. A telegraphed attack is an ordinary attack in one of the shapes the skill system already uses, shown on the ground before it lands.

  

| Shape | Parameters it already carries | Marker |
| :-- | :-- | :-- |
| Strike | `Radius`, `Angle` | A filled circle at `Angle` 360, a cone otherwise |
| Projectile | `Range`, `Radius`, `Speed` | A line of width 2 × `Radius` running to `Range` |
| Aura | `Radius`, `Duration`, `Interval` | A ring at `Radius`, persisting for `Duration` |
| Movement | `Mode`, `Range`, `Radius` | The path the enemy will travel, of width 2 × `Radius` |

  

Those are the same `Shape` and `ShapeParams` columns that `game/Data/WeaponSkills.csv` already uses for player skills, in the same units: radii and ranges in metres. Reusing them means an enemy ability is authored the same way a player skill is, and that the marker can be drawn from the ability's own numbers rather than authored twice and allowed to disagree.

  

**A marker stays on the ground until the blow it warns of has landed** (2026-12-09, issue #3217). For a strike that is the end of the wind-up. A lobbed shot -- one that arcs onto a circle where it comes down: the Brute's thrown rock, the Gatekeeper's Soulfall and the Corrupted Sentinel's Brimstone Mortar -- is still in the air when the creature lets go of it, so its circle stays until the shot lands: 0.78 seconds after release over 3 metres, 1.43 over 10. A shot removed in the air takes its circle with it. A flat shot's lane still goes when the shot is let go, because the shot in flight is its warning from then on. Until 2026-12-09 every marker went at the end of the wind-up, and the owner reported stepping back onto ground whose circle had just gone and being hit by the rock still falling onto it.

  

### **How long a wind-up lasts**

  

**Every telegraph is escaped by walking.** There is no dodge roll and no evade button. Walking is always available to every class, so designing every marker to be walked out of is what makes the promise "every class can clear every telegraph" true rather than aspirational. A Cataclysm's boss is allowed more, in "The wind-up has a ceiling" below (2026-12-05).

  

A Movement skill — one of the seven skill slots, on a cooldown of 5 seconds typically and 3 at the shortest — is a **recovery**, not the intended answer. A player who read the marker too late can still cross it, because the largest legal marker is smaller than the shortest Movement-shape skill range. It is never required.

  

**Markers differ in how much time they leave, not in which button answers them.** The rules are set out immediately below, and the ceiling that makes a large marker genuinely harder follows under the heading after that.

  

A walk-out wind-up has to last long enough for the slowest class to notice the marker and walk clear of it:

  

    Wind-up seconds = 0.4 + Radius ÷ 3.5

  

**0.4 seconds is the reaction allowance.** Simple visual reaction time is 200 to 250 milliseconds, and reaction to a new stimulus appearing on a screen is measured at 300 to 500 milliseconds. 0.4 sits in that band. It is not the fastest a person can react; it is what an ordinary player can do reliably while also doing something else.

  

**3.5 metres per second is the slowest class.** The Ritualist moves at 3.5, the Masochist at 4.0 and the Ravager at 4.6. Designing against the slowest means every class can clear every telegraph, and the faster classes clear it with margin rather than only just.

  

**A wind-up is at least as long as the animation that shows it.** The formula gives the least time a player needs, and the animation can need more. The Brute tears a rock out of the ground and throws it in 1.67 seconds, from the first frame to the rock leaving its hand, where the formula gives its 2.1 metre circle 1.0, so its wind-up is 1.67. Playing the animation faster to fit the marker was tried first, and the project owner judged it by playing on 2026-08-09: "his arms do move too fast". Ruled 2026-12-21, issue #416.

  

**The Hellhound's charge was the one exception until 2026-12-24.** The project owner kept its warning at 0.83 seconds (2026-11-21, "Keep them as they are", issue #2808), and its animation of 1.13 seconds was played faster to fit. Its own body has a movement of exactly 0.83.

  

**The attack lands at the wind-up's own length, not later.** An enemy decides what to do four times a second, and until 2026-11-21 an attack landed on the first of those decisions at or after its wind-up had run, so a 1.4 second wind-up landed at 1.5 and a 1.3 second one at 1.5. Since issue #2808 the landing is checked every frame, so it arrives at the stated length and at most one frame after it. The owner chose that on 2026-11-21: each one lands exactly on time instead of waiting up to a quarter second extra.

  

### **Which attacks get a telegraph**

  

**An attack is telegraphed when its wind-up fits inside half the enemy's attack interval.** Half, not all of it, because an enemy that spends its whole cycle winding up is never actually attacking, and a marker that is on the ground continuously stops being a warning.

  

Rearranged, that gives the largest area each enemy can telegraph, straight from the attack intervals in `sim/cataclysm_sim/enemy_stats.py`:

  

    Largest telegraphed radius = 3.5 × (attack interval ÷ 2 − 0.4)

  

| Enemy | Attack interval | Largest telegraphed radius | Telegraphed? |
| :-- | :-: | :-: | :-- |
| Imp | 0.9 s | 0.2 m | **No** |
| Hellhound | 1.1 s | 0.5 m | **No**, for its basic attack |
| Corrupted Sentinel | 1.0 s | 0.4 m | **No** |
| Abyssal Warden | 2.4 s | 2.8 m | Yes |
| Succubus | 1.0 s | 0.4 m | **No** |
| Lich | 1.0 s | 0.4 m | **No**, for its basic attack |
| Brute | 1.2 s | 0.7 m | **No**, for its basic attack |
| Gatekeeper | 3.0 s | 3.9 m | Yes |
| Wraith | 1.25 s | 0.8 m | **No**, for its basic attack |
| Shieldbearer | 1.4 s | 1.0 m | **No**, for its basic attack |
| Archer | 1.0 s | 0.4 m | **No** |
| Legionary | 1.0 s | 0.4 m | **No**, for its basic attack |
| Gunner | 1.5 s | 1.2 m | **No**, for its basic attack |
| Diver | 1.1 s | 0.5 m | **No**, for its basic attack |
| Centurion | 1.6 s | 1.4 m | **No**, for its basic attack |
| Rift Duelist | 1.2 s | 0.7 m | **No**, for its basic attack |
| Voidling | 0.9 s | 0.2 m | **No** |
| Angler | 1.5 s | 1.2 m | **No**, for its basic attack |
| Gorge | 2.0 s | 2.1 m | **No**, for its basic attack |
| Unburied | 1.1 s | 0.5 m | **No**, for its basic attack |
| Pallbearer | 1.8 s | 1.8 m | **No**, for its basic attack |
| Walking Grave | 2.4 s | 2.8 m | Yes: a circle of 4 m, on its own 7 s cooldown |
| Nailer | 6.5 s | 10.0 m | Yes: three circles of 1 m |
| Splinterer | 2.5 s | 3.0 m | Yes: a lane 0.8 m wide |

  

**A marker smaller than 1 metre is not a telegraph.** It is smaller than the creature standing in it, so there is nowhere to walk. The Imp at 0.2 m, the Hellhound at 0.5 m and the Brute at 0.7 m fall below that, which is what puts them in the No column rather than a judgement about what those creatures are like.

  

**The Brute joined that list on 2026-08-09, and it does still telegraph.** Its attack interval was shortened from 1.6 seconds to 1.2 by play testing, which took the largest marker its basic attack could draw from 1.4 metres down to 0.7. Its stomp is unaffected and still draws a 3.5 metre circle, because an ability on a cooldown is telegraphed against that cooldown rather than against the attack interval — the rule stated below. This column is about the basic attack alone.

  

**The Succubus and the Corrupted Sentinel no longer telegraph their basic attacks, by either rule.** Both are quick casts since 2026-11-21, the second kind of attack described below, which draw no marker at all; and both fire every second since the same day, the owner's requirement that they be "a basic attack sort of thing", which leaves a marker of 0.35 metres, under the 1 metre floor. Until then their 2.0 and 2.6 second intervals allowed 2.1 and 3.2 metres.

  

**That result is the design the document already asserts, arrived at from the numbers rather than assumed.** Section X says of the Imp that "a single Common enemy is not the threat, a pack is". An Imp that could telegraph would be individually dangerous and would stop being swarm fodder. The rule produces that outcome without anybody choosing it per enemy.

  

**An ability on a cooldown is telegraphed against its own cooldown, not the attack interval.** The Hellhound's charge is a Movement-shape ability rather than its 1.1 second basic attack, so it is telegraphed even though its basic attack is not. Substitute the cooldown for the attack interval in the formula above.

  

### **The wind-up has a ceiling, and that is what makes radius mean difficulty**

  

There is **one** wind-up formula and one kind of telegraph. Every marker is escaped by walking, and every class can clear every marker. What separates a mini-boss's signature attack from a Brute's stomp is not a different rule; it is that the big one leaves the player almost no time to spare.

  

**The wind-up stops growing at 2 seconds.**

  

    Wind-up seconds = the lesser of (0.4 + Radius ÷ 3.5) and 2.0

  

**Why a ceiling is needed at all.** Without one the formula hands the player back exactly as much ground as a bigger radius takes away — that is the property stated above, that the escape margin is 2.3 metres at every radius. A bigger marker denied more ground and warned for longer and was no harder to escape. Above the radius where the wind-up reaches 2 seconds the warning stops growing while the ground to cross keeps growing, so **the margin falls by one metre for every metre of radius.** Radius finally means difficulty.

  

**A telegraph caps at the radius where the slowest class still has its full reaction allowance and nothing more.**

  

    Cap = 3.5 × (2.0 − 0.4) + the contact distance

  

For a creature with the standard 0.48 metre body that is **6.5 metres**. Above it the slowest class cannot both react and walk clear, which is the point at which an attack stops being a telegraph and becomes a damage event. So the promise that every class clears every telegraph with at least the stated reaction allowance is now a property of the rules, true at every legal radius, rather than something to be checked attack by attack.

  

| Radius | Wind-up | Slowest class's spare time |
| :-- | :-: | :-: |
| 3.50 m (the Brute's stomp) | 1.40 s | 0.657 s |
| 5.60 m | 2.00 s | 0.657 s |
| **6.50 m (the cap)** | **2.00 s** | **0.400 s** |

  

**The 2 second ceiling is a judgement.** Nothing derives it. It was already the longest telegraph in the game when it was adopted, so it changed no existing attack, and no shipped game in the genre publishes a telegraph duration to check it against. `docs/DECISIONS.md` records the reasoning and what was rejected.

  

**The cap stays under the shortest Movement-shape skill range.** The ten Movement-shape skills in `game/Data/WeaponSkills.csv` have ranges of 8, 9, 10 and 12 metres, so the shortest escape any build can have is **8 metres** — the Sword's charge and the Axe's leap. At 6.5 metres the cap clears that by 1.5, so a player who read the marker too late can still cross the whole area with a Movement skill from dead centre. That is a recovery, not the intended answer.

  

**The cap applies to every attack, whether or not it draws a marker.** The two rules on this page answer different questions. The wind-up has to fit inside half the cycle, which only means something for an attack that has a wind-up. The cap asks whether the player can cross the area at all, and that does not depend on anything being drawn: an unmarked area past the cap is worse than a marked one, because it is unavoidable and unannounced as well. An attack escapes being marked by being fast, so exempting the unmarked ones would exempt exactly the dangerous case.

  

**One exemption: an aura held on for as long as the creature lives.** The Succubus's Dominion is the only one designed, and its 8 metre field is over the cap. The cap is about a moment — whether the player can be clear by the time an attack lands — and a field that is simply on has no moment it lands. The player may walk out of it whenever they choose, and the stated counter is killing the caster, which ends it at once. An aura on a cooldown is not exempt: it fires at a moment like anything else, so it draws a marker and is capped.

  

**One exception: a Cataclysm's boss, since 2026-12-05.** After playing the Psyker the project owner said, verbatim: "and much larger aoes on some of his attacks... it takes no effort to avoid them", and: "Also, make sure that boss actually does damage. Not everything needs to be some slow wind up ability the player can dodge, it's ok if they get hit by stuff. This is a gear check as well as a boss fight". Asked how, they chose "Bigger, same warning", whose description read: "Bosses may go past 6.5 m without a longer warning, so the slowest classes sometimes need a movement skill to get out." The coordinating session ruled on that under the owner's delegation. For a Cataclysm's boss, and no other creature:

- **Its areas may be larger than their wind-up lets the slowest class walk out of, with the warning left as it was.** Since the owner's third play of 2026-12-05 the Psyker's areas centred on the player follow one rule, a judgement of the coordinating session's: radius = speed x (warning - 0.3 s), 0.3 seconds being the time to see the marker. **Since the owner's sixth play of 2026-12-05 the speed is 5.92 m/s**, the speed the owner's character moved at in that fight, assumed for a player at the end of tier 1; the owner, verbatim: "I'm not sure what it is, maybe its abilities need shorter cooldowns or something to make it interesting. I think we can assume a player at the end of t1 will have a higher movespeed like I do." Every one of these areas is warned 1.1 seconds, so each radius is 4.736 metres rounded down to the 10 centimetres: Hurled Ruin's burst is 4.7 metres (its 0.7 second lift and 0.4 second flight), Dive's line 9.4 metres wide and Mind Rain's circles 4.7 metres. A player at 5.92 m/s walks out from the middle with nothing to spare; one at the default walking speed of 4 m/s (`ACataclysmPlayerCharacter::DefaultWalkSpeedCmPerSecond`) cannot, and a Movement skill can. From the third play until the sixth the speed was 4 m/s: 4.4 metres over 1.4 seconds for Hurled Ruin and Mind Rain, and 9.6 metres wide over 1.5 seconds for Dive. Until the third, Dive's line was 8 metres wide, Mind Rain's circles 4 metres, and Hurled Ruin had no marker. Such an area stays under the shortest Movement-shape skill range, 8 metres, so a Movement skill always gets out.
- **An attack that kills from full health and reaches the whole room is escaped by cover, not by walking.** The Psyker's Psychic Nova and its finale, Psychic Collapse with none of its bodies killed, strike from the room's middle and spare what a wall or a stone pillar stands in front of, and only the ground they can reach is marked. Psychic Collapse with one or two bodies killed is smaller and can also be walked out of in its warning. Until 2026-12-05 Psychic Collapse was the cap for the body the boss stands in, 6.72 metres for its unscaled 0.7 metre body and 7.76 metres at the Cataclysm Boss rung.
  **Cover may take a Movement skill to reach.** The walk-out rule above is about open floor: it sets how long a marker on open floor warns, so that every class can walk out of it. It does not promise that cover can be reached on foot. Since the owner's seventh play of the Psyker's fight, 2026-12-06, the stone pillars are 2 metres across, half what they were, and the worst-placed player at the default 4 metres a second is 3.4 seconds from cover, more than the 2.8 seconds Psychic Collapse's 3.1 second warning leaves after 0.3 seconds to see it. The project owner, verbatim: "I think we should cut the width of the pillars by around half, it's ok if the player needs to use a movement skill to get to safety so don't adjust the speed of the abilities." No warning time or speed changed.
- **The telegraph rule protects the player from its heavy hits only. Its steady damage is meant to land**, and need not be avoidable by walking: a quick cast (the Psyker's Psychic Bolt, under the quick cast rule below), an aura held on (its Psychic Pressure, under the exemption above), and **damage from its protectors for as long as they stand** (the Psyker's pillar shots, each of which can be stepped aside from in flight), whose stated answer is breaking them. Until the second play of 2026-12-05 those were beams that could not be dodged, and the owner rejected them (below).

  

**A large telegraph looks different from a small one.** The player has to read the size at a glance, and radius alone is not readable in a fight. That is presentation, and it no longer implies a different rule.

  

**There used to be a second tier here**, for areas larger than the walk-out limit, escaped with a Movement skill instead of by walking, with its own wind-up of `0.8 + Radius ÷ 16`, its own 8 metre cap and a 5 second minimum cooldown. It was deleted on 2026-08-09 for two reasons. It was unreachable: the walk-out limit grows with the cooldown and its cap did not, so above a 5.36 second cooldown every legal radius was already a walk-out radius, and no designed attack was ever in it. And it would not have done its job: its escape margin was 13.7 metres at every radius against the walk-out tier's 2.3, so it was between identical and twice as forgiving — never harder.

  

### **The second kind: a quick cast, which draws no marker**

  

From the owner's playtest of 2026-11-21: "Not everything needs a big windup and cast animation, sometimes enemies should be able to just shoot a fireball at you as long as you can see it." Issue #2808.

  

**A quick cast is a flat projectile fired half a second after the enemy decides to, with no marker on the ground.** The bolt in flight is the warning, and the player steps around it. It is the second kind of attack beside the marked one above, not a change to it: every area, every lob and every charge keeps its marker and its wind-up.

  

**It is fair only if the bolt can be stepped around once it is seen**, so the walk-out rule is asked of it with the flight counted. A bolt that does not pierce flies with a 40 centimetre body and goes off where it stops — against what it touches, or at the point it was aimed, which is where the player stood — hitting everything within its `Radius`. So from the moment the cast begins to the moment the bolt arrives there must be at least the reaction allowance plus the time for the slowest class to walk out of that radius with its own body's 0.42 metres:

  

    Cast + Distance ÷ Speed ≥ 0.4 + (Radius + 0.42) ÷ 3.5

  

Three conditions follow, and `sim/cataclysm_sim/enemy_abilities.py` checks all three for every quick cast:

- **It is a flat bolt with a speed**, not a lob. A lob lands on an area, and an area keeps its marker.
- **Its radius is under the 1 metre marker floor.** A radius of a metre or more is an area arriving at the player's feet, which is what a marker is for. Before 2026-11-21 Soulfire carried a 3.15 metre radius and Siege Bolt 2.1, the half-widths of the lanes they marked, so each went off in a blast that size where it stopped; with no marker nobody could leave that in the bolt's flight.
- **It can be stepped around inside its own range.** Closer than the distance the rule gives, it cannot, and that is accepted: it is inside the reach a melee build stands at.

  

| Quick cast | Cast | Radius | Speed | Stepped around from |
| :-- | :-: | :-: | :-: | :-: |
| The Succubus's Soulfire | 0.5 s | 0.5 m | 1200 cm/s | 1.95 m |
| The Corrupted Sentinel's Siege Bolt | 0.5 s | 0.5 m | 1400 cm/s | 2.28 m |
| The Lich's Grave Bolt | 0.5 s | 0.5 m | 1200 cm/s | 1.95 m |
| The Archer's Arrow | 0.5 s | 0.4 m | 1500 cm/s | 2.01 m |
| The Gunner's Spread Shot | 0.5 s | 0.4 m | 1500 cm/s | 2.01 m |
| The Psyker's Psychic Bolt | 0.5 s | 0.5 m | 1400 cm/s | 2.28 m |
| The Angler's Bolt | 0.5 s | 0.5 m | 1200 cm/s | 1.95 m |

  

**What the genre settles, and what it does not.** In Path of Exile an ordinary caster monster fires a projectile with no ground marker after a cast, and the projectile is the warning: the Goatman Fire-raiser's Fireball casts in 1.33 seconds, the Ironclad Arsonist's in 0.85 and the Vaal Fanatic's in 1.2, against 0.75 for the player's own Fireball gem (poedb.tw). Ground markers and long delays are kept for areas: Diablo IV's Frozen elites explode after 3 seconds and its Terrifying pentagrams after 2, and Diablo III's Arcane Enchanted beam starts 2 seconds after its cast (Maxroll's elite affix guides). So the split between a bolt seen in flight and a marked area is the genre's. **The half second is a judgement**: quicker than every caster monster found, because the owner asked for quicker, and the reaction allowance plus a tenth so the cast is long enough to see. The 0.5 metre radius is a judgement too. No source publishes a rule for either. `docs/DECISIONS.md` records the sources.

  

### **What the player can do during a wind-up, and what the attack does**

  

- **The area is fixed when the wind-up starts.** It does not follow the player. An attack that tracks cannot be walked out of, which would make the wind-up decorative.
- **The player can do anything during it.** Attacking, casting and using a Movement skill are all allowed. A wind-up that stops the player acting is a stun with a warning, and stuns are governed separately.
- **Leaving the area avoids the attack completely.** Not reduced damage — nothing. Partial credit for a dodge means the correct play is to ignore telegraphs and stack mitigation, which is the behaviour this whole section exists to prevent.
- **The enemy is committed once the wind-up starts.** It does not cancel because the player left. Committing is what makes a telegraph a chance to punish the enemy rather than only a chance to survive it.
- **Interrupting the enemy cancels the attack.** This is what makes crowd control offensive rather than only defensive.

  

### **Twenty markers on screen at once**

  

This is the failure the genre is worst at. Diablo IV has shipped complaints that ground markers disappear into the visual noise of a dense fight, and that its own warnings are inconsistent about which attacks get the dramatic treatment.

  

**The rule above solves it rather than needing a separate fix.** Only enemies with an attack interval of 1.37 seconds or more can telegraph anything, and the two swarm enemies — the Imp at 0.9 and the Hellhound at 1.1 — are excluded by their own attack speed. A pack cannot fill the screen with markers, because the creatures that come in packs do not produce any. The markers that do appear come from the slow, heavy, individually dangerous enemies, which are also the ones that arrive in small numbers.

That 1.37 is not a chosen number; it falls out of the formula above. The smallest useful marker is 1 metre, so the smallest cycle that can carry one is `2 × (0.4 + 1 ÷ 3.5)`, which is 1.371 seconds. **This paragraph said 2 seconds until 2026-08-08 and that was wrong** — it excluded the Brute, whose interval moved to 1.6 after play testing, and the baseline enemy at 1.5. Both can telegraph. The conclusion about swarms was never affected, because the two enemies it names are below the real threshold as well as the stated one.

  

**Two markers of the same shape overlapping is one marker, drawn once.** This matters at the Gatekeeper, where phases can stack area attacks, and it is the case that produces unreadable overlap everywhere else.

  

## **Enemy Modifiers**

Enemy modifiers apply to an **individual enemy**, and are separate from the dungeon modifiers in section VIII, which apply to a whole dungeon.

  

An enemy carries **one modifier per rarity above Common**:

  

| Rarity | Enemy Modifiers |
| :-: | :-: |
| Common | 0 |
| Elite | 1 |
| Legendary | 2 |
| Herald | 3 |
| Boss | 4 |
| Cataclysm Boss | 5 |

  

**Common enemies carry no modifiers at all.**

  

**Ruled 2026-12-06, not yet built: a dungeon fills with the creatures of every active Cataclysm.** It replaces the
rule in the next paragraph, which is today's game, once it is built. The project owner, 2026-12-06, verbatim:
"Well that's the point of having resistances, eventually you'll need to cap all 8. So yes, we do want mixed cataclysm dungeons spawning in enemies from all active cataclysms, and those enemies carry their damage type, modifiers shouldn't change their damage type."

- **Each dungeon keeps one main Cataclysm**, the one that sent it.
- **Half its enemies are the main Cataclysm's**, and the other half are spread as evenly as possible over the
  other active Cataclysms: no other Cataclysm gets a second enemy before each has one, and when they do not divide
  evenly, which ones get the extra is picked at random. At tier 1 every enemy is the main Cataclysm's.
- **Each enemy deals its own Cataclysm's damage type**, whatever its modifiers are. A dungeon with enemies of several
  Cataclysms is what makes a player raise more than one resistance.
- **Each modifier an enemy rolls has a 50% chance of coming from the main Cataclysm's list**, and otherwise comes from
  the other active Cataclysms' lists. Generic modifiers stay open to every enemy.
- **An enemy's drops lean toward its own Cataclysm.**
- **The player can tell the Cataclysms' enemies apart**: each Cataclysm's enemies carry a colour tint, and the name
  over the enemy and the creature panel say which Cataclysm it belongs to. This holds for a Cataclysm's own creatures
  too: the owner, 2026-12-12, "Keep the tint". Not built yet, as the rest of this ruling is not.

**Not settled by the ruling**, and to be decided when it is built: how a Generic modifier's chance sits beside the
50%; how much drops lean toward the enemy's Cataclysm; and whether the creatures a dungeon modifier raises, a Horde
dungeon's waves and a Fallen City's creatures follow the same split. The owner said: "This work doesn't need to be
done now btw, I just wanted to clarify it all before we got too far ahead". `docs/DECISIONS.md`, 2026-12-06.

  

**Today's rule, built, until the ruling above is built:**

**An enemy draws its modifiers from its own Cataclysm's column and the Generic one, and an enemy belongs to the Cataclysm that sent its dungeon (today's rule, replaced by the ruling of 2026-12-06 above once that ruling is built).** A dungeon Death sent fills with Death's creatures: each deals Death damage, meets the player's Death resistance, is struck by "damage against Death", and draws from the Death and Generic columns. This holds while the seven Demonic creatures stand in for Death's and War's own, which are not yet designed: the project owner accepted on 2026-11-24 that "a Death or War dungeon's Demonic bodies belong to that Cataclysm (deal its damage type, draw its modifiers)". It holds for all eight Cataclysms, and for every creature the dungeon places: its floors, a Horde dungeon's waves, the creatures its dungeon modifiers raise (The Reaper in a dungeon War sent is War's, though the row is Death's), and the Cataclysm Boss in the Cataclysm's own dungeon. The Gatekeeper's called Imps are the Gatekeeper's Cataclysm. A Fallen City is sent by nobody, and its creatures belong to the run's newest active Cataclysm (the Cataclysm of the dungeon whose hit felled the city is not recorded). The Corrupted Stalker and the corrupted double are not the Cataclysm's creatures: each deals its own build's damage type, the Stalker its entry's and the double the one its character chose at creation. The things a dungeon modifier stands on a floor to be destroyed are not creatures and keep their own type. **Soul Harvest's "demons" are the dungeon's own creatures**, whichever Cataclysm sent it, so the row works in a Death or War dungeon as in a Demonic one. `docs/DECISIONS.md`, 2026-11-25.

  

**Enemy modifiers do not change an enemy's score.** They are mechanical effects rather than stat increases: a burning aura deals its own damage, and a charm stops the player dealing damage for a few seconds. Scoring them as well would count the same difficulty twice, once in the effect and once in the larger health and damage pool that a higher score produces.

  

This is the opposite of dungeon modifiers, which do carry a score. That difference is deliberate. A dungeon modifier is environmental and applies to everything inside the dungeon, so a score is the only way its difficulty is expressed at all. An enemy modifier is already expressed by what it does.

  

### **The Void's enemy modifiers**

All nine work since 2026-12-22. Touch of Nothing is the ninth; its sentence says all of it. A creature that takes no
hostile action does none of them. When one dies or is taken as a thrall, its field and its echoes end, and a rift or a
patch it left stays for its own time, as Lingering Decay's zones do. A Gatekeeper and a Cataclysm's own boss
never draw Void Twin, because each is the only one of its kind on its floor.

| Modifier | What it does |
|---|---|
| Void Twin | The first time one hit takes more than 10% of its maximum health and it lives, it splits, once in its life: a Common of its kind stands beside it and each has half of the health that was left. The copy pays nothing |
| Void Rift | Every 6 seconds, with a player within 20 metres, a 2 metre circle is drawn at the player's feet. A second later a rift opens there for 5 seconds and deals half of one of its hits each second |
| Nullification Field | A 4 metre ring stands round it for 4 seconds, then is gone for 4. Inside it a player can use only the basic attack |
| Crawling Insanity | Its hits inflict madness for 3 seconds, inside the 5 second limit that stun and fear share |
| Echoes of the Void | 25% of the health taken from it is dealt back to whoever took it 3 seconds later, as Void damage their defences reduce. It cannot kill the player |
| All Consuming | Its hits lay Void Splinter at the strength of 2 stacks: 2% of current health each second for 4 seconds |
| Corrupted | Every 5 seconds, with a player within 20 metres, it leaves a 3 metre patch at its feet for 10 seconds: a tenth of one of its hits each second, and only the basic attack in it |
| Event Horizon | At its death a hole stands for 5 seconds. Every drop within 6 metres is drawn to it and destroyed when it closes. Nothing but a drop is touched |

**A maddened player with no living minion can use only the basic attack**, whatever maddened them. With a minion, the
minion turns on them. `docs/DECISIONS.md`, 2026-12-22.

  

### **How an enemy's rarity is shown**

**A rarity above Common is said in a word over the creature: Elite, Legendary,
Herald, Boss, Cataclysm Boss.** A Common enemy is not marked at all. Common is
60% of what spawns, so a word over every one of them is a word over most of the
screen, and what is worth noticing is the exception.



**It appears before the fight, not during it, and that is the point.** The health
bar over a creature deliberately waits until the creature has been hurt. A rarity
cannot: the design's rule that a boss cannot be stunned at all is worth nothing
to a player who finds that out by spending the stun, and the extra modifiers a
rarer creature carries change how it should be fought rather than how long it
takes. Path of Exile's own forum carries the complaint this avoids -- in a large
pack it is "impossible to know if one of them is an 'elite' mob without first
killing everything, or seeing one of its mods go off".



**The word is not coloured, and that is deliberate rather than unfinished.** The
word already says which rung it is, so a colour would be a second copy of
something the player has read. There is also nothing to take: the eight colours
in the Interface Colour section are **gear** rarities, a different ladder with
different names and one more rung, and this ladder has never been assigned any.
Giving it six is a separate decision and belongs in the workbook first.



**A panel at the top of the screen shows the rest, on hover.** The word over the
head answers "which of these should I look at"; the panel answers "what is this
one". It carries **its name, its rarity, its health and its modifiers**, and the
modifiers are the reason it exists -- one per rung above Common, up to five for a
Cataclysm Boss, and a word over a head has no room for them. Last Epoch puts the
same information in the same place, and Path of Exile has both a marker on the
creature and a panel at the top for the same division of labour. `DECISIONS.md`
names the sources.



**Every rung is described, including Common, which is the opposite of the rule
above.** A word over the head is refused for a Common because it would be a word
over most of the screen. Nothing is cluttered by the panel: the player pointed at
one creature and asked what it is, and "Common Brute" is the answer to that
question.



**A modifier is named and not explained.** The design gives each one a full
sentence, and five sentences at the top of the screen during a fight is a wall of
text over the thing being fought. Path of Exile names modifiers the same way and
its players learn them.



**The panel stays for a second after the cursor leaves the creature.** Pointing
at one creature in a pack means putting the cursor on a body that is moving and
being fought around, and often smaller than the cursor travels in one flick of
the hand. Without the hold the panel is unreadable for exactly the creature it
matters most for. Pointing at a **different** creature replaces the panel at once
rather than waiting, so moving between two enemies never shows the wrong one.



### **What dying looks like**

**A creature plays a death animation and its body is removed when the clip
ends.** Before this it was removed on the frame after the killing blow and
played nothing, which reads as a fault even when everything behind it is
correct. Death is the most visible moment in a fight and this project settles
combat by playing it.



**A creature with more than one death clip draws one per death.** The Abyssal
Warden's art has two. Choosing by how the creature died -- burnt, crushed,
shot -- is a larger design that would need the damage type carried into the
death, and nothing carries it.



**The body goes when the clip ends, and corpses do not remain.** Leaving them
is a look rather than a requirement, and it costs one actor each on a floor
the design expects to hold a great many creatures. If corpses are ever wanted,
this is the sentence that would change.



**A creature with no art is still removed on the next frame.** Five of the
seven vertical slice creatures have no art and fight as a placeholder
cylinder, which has nothing to play. That is stated rather than left as an
accident, because it is what most creatures do today.



### **What being hit looks like**

**A creature struck by a blow flinches away from it.** It plays one of four
clips -- struck from the front, from behind, from its left or from its right --
chosen by whichever of four quarters around its facing the blow came from.
Before this a creature kept walking or standing exactly as it was, and a hit
read as a hit that had not landed.

**Only a landed hit flinches.** A blow that was evaded, or mitigated to nothing,
does not; nor does a tick of damage over time. The flinch shows the same blows
the impact burst does.

**A flinch never interrupts what the creature is committed to.** The enemy is
committed once the wind-up starts, so a creature winding up, swinging, casting
or charging takes the blow without flinching, and its attack lands when it was
always going to. The clip of a swing, a cast or a wind-up that starts during a
flinch replaces it at once, and nothing an attack does ever waits for a flinch
to end.

**One flinch at a time.** No flinch starts while one is playing, so the clip's
own length is the rate limit and a creature hit five times a second still
finishes each one.

**A creature that is dead, stunned or knocked down does not flinch.** It is
already showing what happened to it.

**The player's own dead flinch too**, the same blows shaking a Barrow Guard, a
Husk, a Bone Reaper or a Skeletal Mage for 0.27 seconds, at most once in 1.5
seconds and never while it rises or strikes. Only its trunk, skull and arms move,
so one that walks walks on, and nothing it does is delayed. Ruled 2026-12-24.



## **Enemy Score Formula**

Every enemy's score is built from **the width of its difficulty tier**: the gap between the maximum Power Score a player is expected to reach at the end of this tier and the end of the tier below. Nothing in the formula multiplies. Each contribution is a fraction of that width, or a flat number of points, and they are added.



Write **W** for the tier width and **Pmin** for the previous tier's maximum. Write **f** for the floor ratio, which is the current floor divided by the total floors, and **m** for the middle floor, which is the total floors divided by two and rounded up.



    Enemy Score = round(
        Pmin + W x 0.9 x f                          the baseline for this depth
      + W x Type Weight                             which kind of dungeon
      + W x Subtype Weight                          which variant of it
      + W x Rarity Weight                           what kind of enemy
      + Floor Scaling Base / 20 x f + Floor x 0.5   procedural depth
      + (Floor - m) x Tier x 1.2                    depth tension
      + Modifier Score                              the dungeon's modifiers
    )



**Rounding is JavaScript's, not Python's.** Halves go up rather than to the nearest even number. The formula is built from halves and fifths so exact .5 values are common, and the difference showed up on about 2% of inputs.



**Depth tension is negative above the middle floor and positive below it.** An enemy on floor 1 of a 10-floor dungeon is worth less than the tier baseline; one on floor 10 is worth more. That is what makes going deeper the thing that raises difficulty, and it is why one dungeon floor costs one day.



**THIS FORMULA IS NOT AUTHORED HERE.** It is a transcription of `sim/cataclysm_sim/scoring.py`, which is a verified port of `src/utils/calculateScores.tsx` in the separate, private `sdubois777/DungeonSimulator` repository. That file is authoritative for every number in this section. `sim/verify_scoring_port.py` checks the port against it, and `tools/tests/test_enemy_score_formula.py` checks this section against the port. Changing a number here changes nothing; it only makes this section wrong.



**An earlier version of this section documented a different formula**, which multiplied a base score by a rarity multiplier, a dungeon type multiplier and a subtype multiplier. That was the model's first-commit form from January 2025. It was replaced upstream by the version above and this document was never re-exported, so the section described a formula the game had not used for a year. Issue #30 records how that was found.



## **Parameter Values**

### **Rarity Weights**

| Enemy Rarity | Weight |
| :-: | :-: |
| Common | 0 |
| Elite | 0.05 |
| Legendary | 0.1 |
| Herald | 0.15 |
| Boss | 0.3 |
| Cataclysm Boss | 0.5 |



**There is no Rare tier.** It existed in the first-commit version of the model and does not exist now.



**A weight is a fraction of the tier width, added.** A Boss is not two and a half times a Common enemy, which the superseded multiplier table said. It is 0.3 of one tier's width above it. On the last floor of a 10-floor Basic dungeon with no subtype at tier 8, a Common enemy scores 6,273 and a Boss scores 6,609: about 5% apart, not 150%.



**This is where the Overwhelm ladder in section IV comes from.** Rarity raises Enemy Score, and Overwhelm is rated against the gap between Enemy Score and Player Power Score as a share of tier width, so the rarity weight IS the share of mitigation that rarity strips. No per-rarity Overwhelm number is written anywhere and none is needed.



### **Dungeon Type Difficulty Weights**

| Dungeon Type | Weight |
| :-: | :-: |
| Basic | 0.0 |
| Quest | 0.05 |
| Fallen City | 0.1 |
| Cataclysm | 0.2 |



### **Subtype Difficulty Weights**

| Subtype | Weight |
| :-: | :-: |
| None | 0 |
| Timed | 0 |
| Horde | 0.05 |
| Siege | 0.05 |
| Cow Level | 0.1 |
| Elite | 0.15 |
| Volatile | 0.17 |
| Sacrificial | 0.2 |



**Timed carries no weight, deliberately.** A time limit is a constraint on the player rather than on the enemies, so it changes nothing about what an encounter is worth.



**This table is not how often a subtype appears.** It is how much harder one makes a dungeon. How often each is rolled is a separate table with separate numbers, immediately below, and the two are near-inverses of each other: Sacrificial is the hardest and among the rarer, Timed adds no difficulty at all and is the commonest. Both headings say which quantity they are for that reason.



### **Subtype Spawn Weights — how often each one is rolled**

| Subtype | Spawn weight |
| :-: | :-: |
| Timed | 19.7 |
| Horde | 19.7 |
| Elite | 16.4 |
| Volatile | 16.4 |
| Sacrificial | 13.3 |
| Siege | 7.5 |
| Cow Level | 7 |

A Cataclysm dungeon cannot be a Cow Level or a Siege; for that kind the excluded weight is shared by the others in proportion. (The Siege was added on 2026-11-02: the earned boss stands on no city, and a Siege's whole effect is a daily bite on its city.) A Quest dungeon does not use these weights: its Cataclysm fixes its sub-type (see Dungeon Sub-Types).



**Every dungeon a surge creates has a subtype.** There is no “none” outcome and no row for one. Until 2026-09-05 there was, and it was the commonest at 34 in 100; the seven that remain were rescaled to take up that share while keeping their order.

**The Siege was halved from 15 to 7.5 on 2026-09-06**, and the slack it gave up went to the others, so the table still totals 100. The project owner ruled it on [issue #1349](https://github.com/sdubois777/Cataclysm/issues/1349) — verbatim, “Halve the rate and cut the growth” — after 34,000 simulated campaigns showed a Siege at 15 in 100 taking the earned Cataclysm dungeon, the route this document treats as the ordinary way to win, from 84% of campaigns down to 8%. The other half of that ruling is in the Siege row of the sub-type table above: its growth went from 10 points a day to 2.5. **The 1% daily share of a city’s maximum was left exactly where it was**, which is the separate ruling of 2026-09-05 that a siege does not care how thick your walls are.

**The Cow Level did not rise with the others; it is still 7.** Sharing the Siege’s slack across all six carried it to 7.617647, above the Siege, which made the Siege the rarest subtype in the game and reversed the order every earlier version of this table had. Nobody chose that — it fell out of the arithmetic. On [issue #1369](https://github.com/sdubois777/Cataclysm/issues/1369) the project owner delegated the answer with one constraint, verbatim — “Your call, but the cow level should be pretty rare” — and the Cow Level was held at the 7 that 2026-09-05’s rescale gave it, with only the five that are neither the Siege nor the Cow Level taking the slack. **The Siege’s 7.5 is untouched.** So a Siege is the second rarest subtype and a Cow Level is still the rarest.

**The five were rounded to one decimal rather than rescaled exactly**, which is the form the owner chose for this same table on 2026-09-05. Siege 7.5 and Cow Level 7 leave 85.5 for the other five, whose earlier shares total 78, so the scale factor is 85.5 ÷ 78 = 1.096154: Timed and Horde 19.73, Elite and Volatile 16.44, Sacrificial 13.15. Sacrificial carries the rounding remainder at 13.3 so that the seven total exactly 100.



**They add up to 100, so each reads as a percentage**, but nothing depends on that. Both the game and the model divide by whatever the total is, so a weight changed on its own changes that subtype's share and dilutes every other.



**A Cow Level is the rarest at 7 in 100**, which is what its loot (twice the gear, at the next difficulty tier's rarity) is paid for with. It was 4 in 100 while a third of dungeons were plain.



**A dungeon can still have no subtype; nothing a surge creates has one.** A dungeon entered outside the empire has none, which is what the difficulty table's “None” row is for.



**A Siege rolled for a city that already holds one is spread across the other six**, in proportion to their weights, rather than being rolled again or left plain. Rolling again would change the depth of every later dungeon in that wave, so the draw already made is re-read into the 92.5 points the other six occupy. Measured over twenty campaigns and 10,914 days: no dungeon at all comes out without a subtype.



### **Floor Scaling Bases**

| Dungeon Type | Base |
| :-: | :-: |
| Basic | 100 |
| Quest | 200 |
| Fallen City | 300 |
| Cataclysm | 400 |



Divided by 20 and multiplied by the floor ratio. This is the only place a dungeon type contributes flat points rather than a fraction of tier width.



### **Base Type Scores**

| Dungeon Type | Score |
| :-: | :-: |
| Basic | 30 |
| Quest | 60 |
| Fallen City | 90 |
| Cataclysm | 120 |



**Nothing reads these.** They are declared in the authoritative source and the current formula does not use them; the Floor Scaling Bases above took over the job. They are listed because the port still verifies them against the source, so they are part of the shipped data, and a reader finding them in the code deserves to be told they do nothing.



### **Player Maximum Power Scores**

The anchor every score is measured against: the maximum Power Score a player is expected to reach by the end of each difficulty tier.



| Tier | Maximum | Tier width |
| :-: | :-: | :-: |
| 1 | 385 | 385 |
| 2 | 883 | 498 |
| 3 | 1508 | 625 |
| 4 | 2225 | 717 |
| 5 | 3078 | 853 |
| 6 | 4057 | 979 |
| 7 | 5120 | 1063 |
| 8 | 6327 | 1207 |



**These are a design choice, not a derived result.** They began as a flat arithmetic progression 283 points wide per tier and were revised at least four times. **Tier width now climbs at every tier**, from 385 to 1,207, at a step between 1.09 and 1.29 times. It did not until 2026-08-05: tier 5 was 1,107 wide where the surrounding trend was about 790, and tier 6 was narrower than tier 5 at 915. Because tier width multiplies every weighted term in the Enemy Score formula, a tier 6 Boss gained less power over a tier 6 Common enemy than a tier 5 Boss gained over a tier 5 Common, and a player at their own tier's ceiling died measurably less often at tier 5 than at the tiers either side. Issue #7 has the measurements. They can be revisited again.



## **Vertical Slice Enemies (Demonic Cataclysm)**

The vertical slice will feature five to seven base enemy types from the Demonic Cataclysm as a proof of concept:

  

| Enemy | Role |
| :-: | :-: |
| The Imp | Fast, swarming melee. Weak individually, overwhelming in packs. |
| The Succubus | Ranged caster. Debuffs player and buffs nearby allies. A quick bolt every second. |
| The Hellhound | Aggressive charger that leaves fire trails. Trail can damage other enemies. |
| The Brute | Heavily armored slow melee. Stomp stun attack. Can be outmaneuvered. |
| The Corrupted Sentinel | Slow ranged. Walks toward the player and plants to fire. |
| The Abyssal Warden (Mini-Boss) | Massive stone and lava demon. High damage resistance. |
| The Gatekeeper (Boss) | Multi-phase towering demon. Each phase introduces new mechanics. |

  

## **Vertical Slice Enemy Behaviour**

The table above says what each of the seven is. This says what each one does.

  

**An enemy ability is written the same way a player skill is**: a `Shape` and its parameters, the two columns `game/Data/WeaponSkills.csv` already carries, in the same units — radii and reaches in metres, durations in seconds. The seven shapes are listed in section V. Nothing about an enemy needs a second vocabulary, and the Attack Telegraphs subsection above already draws a ground marker from those same numbers.

  

**An enemy ability also declares a slot**, one of the seven in `game/Data/SkillSlots.csv`, for the same reason a player skill does: the slot says what kind of thing it is and what its cooldown band is. Only two of the seven behave specially on an enemy.

  

| Slot | What paces it |
| :-: | :-- |
| Basic | The archetype's attack interval, from `sim/cataclysm_sim/enemy_stats.py`. Every enemy has exactly one Basic ability and it carries no cooldown of its own. |
| Aura | Nothing. It is held on for as long as the creature is alive, which is the design document's own rule for an Aura with no `Duration`. |
| The other five | Their own cooldown, which is also what a telegraph on them is measured against. |

  

The machine-readable copy is `ABILITIES` in `sim/cataclysm_sim/enemy_abilities.py`. **Only the Abyssal Warden, the Angler, the Archer, the Brute, the Centurion, the Corrupted Sentinel, the Diver, the Gatekeeper, the Gorge, the Gunner, the Hellhound, the Imp, the Legionary, the Lich, the Nailer, the Pallbearer, the Rift Duelist, the Shieldbearer, the Splinterer, the Succubus, the Unburied, the Voidling, the Walking Grave and the Wraith are designed** — the seven Demonic enemies, Death's six creatures of its own, War's six and the Void's five. The Gatekeeper was the last of the seven, in issue #354; the Wraith and the Lich, Death's caster, followed on 2026-11-26; the Shieldbearer, the Archer and the Legionary on 2026-12-10, and the Gunner, the Diver and the Centurion the same day; the Rift Duelist and the Voidling on 2026-12-21; the Angler on 2026-12-23; the Gorge, the Splinterer, the Unburied, the Pallbearer, the Nailer and the Walking Grave on 2026-12-24.

  

**The Abyssal Warden's description used to end "but vulnerable at legs and back", and it no longer does.** The project owner ruled positional weak points out on 2026-08-09, in these words: "we don't do positional weak points. That's too tedious in a diablo like arpg". Nothing in the project ever implemented damage that varies by where a creature is hit, so the clause described behaviour that did not exist and was not going to. What "high damage resistance" means instead is set out in that creature's subsection below.

  

### **How an enemy notices the player**

  

**Ruled 2026-12-06, built on 2026-12-23** (being hit, the call and the five seconds before it forgets) **and on 2026-12-24** (the cone, the 3 metre ring, walls and who keeps the radius). Until then every enemy noticed the nearest hostile within its notice distance, whichever way it faced and through walls. The owner ruled that ordinary enemies notice by sight instead. The full reasoning, the research and the comparison with the NPC Eyes Sight System PRO plugin are in `docs/Proposal_Sight_Aggro.md`; the sources are in `docs/DECISIONS.md`. Issue [#3188](https://github.com/sdubois777/Cataclysm/issues/3188).

  

The owner, 2026-12-06, verbatim: "Cone for ordinary enemies (Recommended)"; "Yes, it can lose you (Recommended)"; of the plugin, "Agree, don't use it (Recommended)"; and of what the player sees, "It's an arpg, we dont' need to let the player know enemies have realized they're nearby."

  

- **An ordinary enemy that has noticed nobody sees in a cone.** The cone is 120° wide, centred on the way the enemy faces, and reaches as far as its notice distance. A wall between the enemy and a target blocks it. The enemy also notices anything hostile within 3 metres of it, whichever way it faces.
- **Being hit makes an enemy notice the attacker**, wherever the attacker stands.
- **An enemy that notices somebody calls the enemies within 6 metres of it** that have a clear line to it, whichever way they face. They notice the same target.
- **What an enemy raises, calls, splits off or leaves behind when it dies knows at once whom that enemy has noticed**, and forgets them as every enemy does. What belongs to a boss, as a Psyker's three bodies and a Watcher's dropped eyes do, notices to every side as the boss does.
- **Once an enemy has noticed somebody, it chooses its target as it does today:** the nearest hostile within its notice distance, on every think, after a taunt, a Quarry mark and a gadget. So it turns to a minion that is nearer than the player, as it already does.
- **An enemy forgets.** When nothing hostile has been within its notice distance and in its line of sight for 5 seconds, it goes back to seeing only in its cone. For those 5 seconds it keeps going after the last target it had, through walls too.
- **What the ruling left open, decided by the coordinating session on 2026-12-23:**
  - any damage somebody hostile deals counts as being hit, a tick of burning or poison too, and every further damage starts the 5 seconds anew;
  - the attacker is the minion or thrall that dealt the damage; for a trap, a gadget, burning ground and every other device it is the player;
  - as long as nothing hostile is within its notice distance the enemy goes after the attacker, and once something is, it chooses the nearest;
  - only an enemy that saw somebody itself, or was struck itself, calls, once, at the moment it notices; one that was called calls nobody;
  - while the player has vanished nothing chooses them, and if that ends within the 5 seconds the enemy goes after them.
- **Who keeps the radius, whichever way it faces:**
  - an enemy at the Boss or Cataclysm Boss rung notices anything hostile in the whole room or arena it stands in;
  - the creatures of a Horde wave, whose notice distance the arena multiplies so that the wave rushes the player;
  - a rift's hunters, which notice the player from anywhere on the floor, and every other enemy whose notice distance a rule makes larger;
  - an enemy that Madness holds, which attacks whoever is nearest;
  - the player's minions and thralls.
- **An enemy that arrives while the floor is played faces the nearest player within its notice distance**, so that what a rule sends at the player sees them. The floor's own enemies face the entrance until they walk about.
- **Nothing is shown to the player**: no mark above an enemy's head and no cone on the ground. **This is the owner's exception, for this system, to the practice that every system needs a basic UI.**
- **The plugin is not used.** The cone and the wall test are built in the game's own code, on top of the target search issue #1547 made cheap. The plugin stays installed in the engine and is not enabled in the project.
- **Every number here is a placeholder to tune in play:** the 120° cone, the 3 metre ring, the 6 metre call and the 5 seconds to forget. The coordinating session ruled the first three under the owner's delegation of numbers the owner has not stated. The 5 seconds were proposed with the ruling, not derived from a source.

  

**What it changes for the Shadow.** A hit counts as from behind when the attacker stands in the 90° arc behind the target's facing. An enemy that has not noticed the player keeps facing where it faced, so a player who approaches from behind can open with a hit from behind. From Behind, Emberpierce, Gravepoint and Slipstream read that. Veilstep, Danse Macabre and Everywhere at Once count every hit as from behind already, so sight does not change them.

  

### **The Imp**

  

**The Imp has one attack and nothing else, and that is the design rather than an omission.**

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Rend | Basic | Strike | `Radius=1.32; Angle=90; MaxTargets=1` | its 0.9 s attack interval | No |

  

**It cannot telegraph, by the rule the section above already sets.** A 0.9 second attack interval allows a marker of 0.2 metres, which is smaller than the creature standing in it. That is not a choice made for the Imp; it falls out of the enemy being fast.

  

**A second ability is refused for two reasons.** The first is that whatever an Imp does is multiplied by the pack. Ten Imps with one extra ability between them is ten of that ability going off at once, and if it were large enough to telegraph it would be ten markers — which is precisely the failure the Twenty Markers subsection above exists to prevent, arriving from the one enemy that subsection clears.

  

The second is that a second ability cannot be quick. The smallest useful marker is 1 metre, and by the wind-up formula that needs a cycle of at least 1.4 seconds — longer than the Imp's whole attack interval. So any telegraphed ability an Imp had would be the slowest thing it does, and the creature's entire role is that one of them is not worth reacting to. An untelegraphed one is worse: an unavoidable extra hit landing from ten directions at once.

  

#### **Its reach is set by the pack, not by the creature**

  

**Bodies cannot overlap, so a swarm queues in rings around whatever it is attacking.** How many fit in a ring is arithmetic. A body of radius `r` standing `D` from the centre covers `2 × arcsin(r ÷ D)` of the circle, so a full ring holds:

  

    Ring capacity = pi ÷ arcsin(Body radius ÷ Distance)

  

Two body measurements feed it, and both are already in the project. The player's capsule radius is **0.42 m**, from `CapsuleRadius` in `game/Source/Cataclysm/Character/CataclysmPlayerCharacter.cpp`. The Imp's body radius is **0.30 m**, the same as the lesser imp minion's capsule in `game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp`, because it is the same creature.

  

| Rank | Distance from the player | How many fit | Running total |
| :-: | :-: | :-: | :-: |
| First | 0.72 m | 7 | 7 |
| Second | 1.32 m | 13 | 20 |
| Third | 1.92 m | 20 | 40 |

  

**The Imp's reach is 1.32 metres, which is exactly the second rank.** It is set there because the document's own pack figures require it. Section X states that ten Imps kill a geared character in 24.8 seconds and twenty in 12.4. One rank is seven Imps, and seven take 35.4 seconds. A reach that let only the rank in contact swing would make both of the stated figures false, because the eighth Imp onward would be standing behind the first seven doing nothing.

  

Reach is measured centre to centre, which is how the engine measures it: `ACataclysmEnemyController::Think` compares the distance between the two actors' locations against `MeleeReachCm`.

  

#### **Twenty is the cap, and the geometry is the only thing enforcing it**

  

Two ranks are twenty Imps and the third is out of reach, so **twenty is the most that can ever hit a player at once** — the same twenty section X already uses as the lethal pack. A twenty-first Imp stands behind them and waits for one to die.

  

**There is no attack-token rule and there deliberately will not be one.** Limiting how many enemies may swing at once is the standard answer in melee action games: Doom (2016) makes each enemy request a token before attacking, and the Batman Arkham games allow two or three at a time. It is the wrong answer here. This document already commits to ten Imps killing a geared character in 5.4 seconds and twenty in 2.7, and a token limit of two or three would make both false and flatten the difference between a pack of ten and a pack of twenty to nothing. Physical crowding produces the same protection — a player is never surrounded by more than twenty — without capping the damage the design has already promised.

  

#### **A pack is ten**

  

Ten, because this document already names ten as the pack that kills a geared character in 24.8 seconds. It is three more than one full rank, which is what makes the second rank, and therefore the reach above, matter in an ordinary encounter rather than only in a swarm event.

  

**Imps surround; they do not funnel.** Each one takes the nearest free place in the innermost rank that has one. Nothing coordinates the pack and nothing needs to: filling the closest gap produces a ring because a ring is what is left once the closer places are taken.

  

#### **The player can always leave, and it costs the Movement slot**

  

An Imp moves at 6.5 metres per second. The three Demonic classes move at 3.5, 4.0 and 4.6. **Walking away from an Imp is never an escape**, so a pack that has closed cannot be un-closed on foot, and the Movement slot is what breaks it — the same slot the large telegraphs above are designed against.

  

**A Leap and a Blink clear a ring of bodies. A Charge does not.** A leap goes over and a blink is not travel at all, where a charge runs along the ground and meets whatever is in the way. That is a decision this section makes rather than something section V already said, and it is what stops "surrounded" meaning "dead regardless of what you built". Path of Exile 2's most repeated Early Access complaint is being body-blocked by a monster clump with no way out, and its dodge roll deliberately does not pass through monsters; two of this game's three Movement modes do.

**Built on 2026-12-13, for the player's side only.** A Leap or a Blink used by the player or a minion passes through every creature's body and ends clear of them, stepping back along its line when it would end inside one; a wall still stops it. A Smoke Bomb's blink to its cloud passes through the same way. A creature's own Leap is still stopped by a body: restricting the rule to the player's side is a judgement, recorded in `docs/DECISIONS.md` under 2026-12-13.

**A move that your own skill, node or item makes by itself never ends in a chasm and never takes you out of a 1 On 1 arena you are inside. Enemies and the floor can still push or pull you into a chasm.** Ruled by the coordinating session on 2026-12-21; the moves it reaches, and what each does when a place is refused, are in `docs/DECISIONS.md` under that date. A Leap, a Blink and every other move you press a button for goes where you send it, a chasm included.

  

**Bring area damage.** An Imp has 25% evasion and evasion avoids direct attacks only, so a single-target build fighting twenty of them misses a quarter of its swings while an area skill does not. That is the general rule in section X applied to the enemy it was written for.

  

#### **What the engine has to do**

  

The ring behaviour is not scripted. It is what crowd avoidance produces when twenty agents path to the same point and cannot overlap. Unreal's Detour Crowd is the one to use rather than the older RVO avoidance on the character movement component: Epic's own documentation describes Detour Crowd as the system for dense crowds and the one that stops agents being pushed off the navigation mesh, and running both at once causes the agents to jitter. The crowd agent radius is the body radius above.

  

### **The Succubus**

  

**The Succubus is the only enemy in the slice that makes the others stronger, and that is what has to be read off it.** It is a ranged caster with three abilities: a slow bolt fired as a quick cast, a curse on the player, and an aura that buffs every allied enemy near it.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Soulfire | Basic | Projectile | `Range=8; Radius=0.5; Speed=1200` | its 1.0 s attack interval | No: a quick cast, 0.5 s |
| Wither the Living | Support | Debuff | `Range=8; MaxTargets=1; Duration=5; Effect=Withered Touch` | a 10 s cooldown | No |
| Dominion | Aura | Aura | `Radius=8; Effect=Commander` | held on while it lives | No |

  

#### **Its bolt is a quick cast, and it was the largest marked lane until 2026-11-21**

  

**Soulfire is fired half a second after the Succubus decides to, with no marker**, as the second kind of attack in the Attack Telegraphs subsection describes. Its radius is 0.5 metres, so the slowest class can step clear of it from 1.95 metres out. Its speed of 1200 is the slowest player projectile in `game/Data/WeaponSkills.csv`, Magma Quake's; a slow bolt is a readable one, which matters more now that the bolt is the only warning.

  

**What it was.** Until issue #2808 its lane was 3.15 metres to either side, the largest a 2.6 second interval allows, marked for 1.3 seconds — exactly half the interval. That was what "slow but powerful attacks" meant mechanically, and the bolt went off in a blast of the same 3.15 metres where it stopped.

  

**It fires every second, at the damage per second it had.** The owner's requirement of 2026-11-21: "give those quick enemy ranged attacks a 1 second cooldown. They should be a basic attack sort of thing." Its attack interval went from 2.6 seconds to 1.0, and the coordinating session ruled its damage per second held, so its damage share went from 1.60 to 1.60 × 1.0 ÷ 2.6 = 0.6154: an Elite Succubus at tier 8 hits for 3,804 rather than 9,891, at 3,804 a second either way. That share is the first figure to look at if the bolt hits too hard or too softly. Its curse keeps its 10 second cooldown.

**What else reads its hit falls with it.** Infernal Brand's explosion, a Hellfire burst, Holy Repercussions' retaliation and Nothing Is Forgotten's portion are all worth a share of the creature's own hit, so each is 0.385 of what it was for a Succubus. `docs/DECISIONS.md` lists them at tier 8.

  

#### **The curse is chosen from the effect table, not invented**

  

**Wither the Living applies Withered Touch**, which is already in `game/Data/StatusEffects.csv`: it reduces the player's damage output and their mana and energy shield. There is no new effect here.

  

**An innate ability must not duplicate a modifier its own Cataclysm can roll.** Several names in `game/Data/StatusEffects.csv` are also enemy modifiers in `game/Data/EnemyModifiers.csv`, and an enemy carries one modifier per rarity above Common, drawn from its own Cataclysm's column and the Generic one. An ability that duplicated a modifier the same creature could roll would let it hold the effect twice with nothing saying what that means. Withered Touch is in neither the Demonic nor the Generic column, so the Succubus may have it innately. **The draw holds the rule too, since 2026-11-25, for whichever Cataclysm the creature belongs to:** a creature never draws a modifier whose name is an effect one of its own abilities applies or grants. A creature takes the Cataclysm of the dungeon it stands in, so a Succubus in a dungeon War sent is a War creature; its Dominion grants Commander, and it never rolls War's Commander modifier. `docs/DECISIONS.md`, 2026-11-25.

  

**A modifier belonging to a different Cataclysm is not a clash**, because that enemy can never roll it. Two Demonic modifiers, Abyssal Aura and Infernal Brand, are also named in the effect table and are therefore closed to Demonic enemies as innate abilities. Nothing else is.

**Since 2026-11-25 the seven Demonic creatures stand in for every Cataclysm's in that Cataclysm's dungeons and draw its column there** (Enemy Modifiers, above), **so a stand-in can roll a modifier of another column, and one clash exists: the Succubus's Dominion grants Commander, and Commander is also War's enemy modifier `War_Commander`.** A War dungeon's Succubus could therefore have rolled the effect it already gives innately. The War enemy modifier slice closed it in bundle 4, by this subsection's own rule: a creature cannot draw a modifier its innate ability already grants (`UCataclysmEnemyModifiers::ClosedByInnateEffects`), so a War dungeon's Succubus never rolls `War_Commander`. **Since 2026-12-12 a War dungeon holds War's own creatures in squads and no Succubus** (War creature squads slice S1), so this case no longer arises there; the Demonic stand-ins remain in every other Cataclysm's dungeons, Death's included beside its Wraith and Lich, and the Void's beside its Rift Duelist and Voidling. Since 2026-12-23 the Void has no Succubus either: the Angler escorts in its place.

  

**Five seconds, because that is the duration the enemy-applied debuffs in that table state.** Battle Cry and Final Curse both say five, and they are the only enemy-applied entries that give a figure at all.

  

**Ten seconds of cooldown, so the player has as long without the curse as with it.** Ten is also the top of the Support slot's cooldown band in `game/Data/SkillSlots.csv`, which is the slot curses belong to.

  

#### **Three of the seven shapes have no ground marker at all**

  

The telegraph table above draws a marker for Strike, Projectile, Aura and Movement. It draws nothing for SelfBuff, Summon, Deployable or Debuff, and that is not an omission: **there is no ground for a curse to be drawn on.** An ability in one of those four shapes is read off the caster's animation rather than off the floor, and the counter to it is the one the Attack Telegraphs subsection already names — interrupting the enemy cancels the attack. That is what makes crowd control the answer to a Succubus rather than footwork.

  

#### **The ally buff is an aura held on, not a cast**

  

**Dominion grants Commander** — "all nearby allies gain 20% increased movement speed and attack speed", already in `game/Data/StatusEffects.csv` — to every allied enemy within 8 metres, for as long as the Succubus is alive. **Those two stats and not every stat**, set by the project owner on 2026-08-20: the effect had said only "stats", which named none. Both are felt from watching a creature rather than read off a screen, and both compound with how many allies are standing in the field, which is what this enemy is for. Maximum health was ruled out because current health does not rise with it and is clamped down when the buff ends, so an ally walking in and out of the field would lose health from an effect meant to help it. `docs/DECISIONS.md` carries the reasoning. Commander is also a **War** enemy modifier, which a Demonic enemy can never roll, so the rule above is satisfied.

  

**Held on rather than cast, because killing it first is the correct play and only an aura makes that true.** A buff that is cast and then lasts a duration survives the caster, so killing the Succubus achieves nothing until the timer runs out. An aura ends the instant it dies. The Succubus is the only enemy in the slice that changes how the others fight, and the lesson it has to teach is target priority.

  

**Its radius is its own attack range.** The Succubus stands 8 metres from the player, so an ally fighting the player is at most 8 metres from the Succubus. A smaller radius would buff nothing at the moment it matters; a larger one would buff a fight the Succubus is not in.

  

#### **It holds its ground and does not kite**

  

The Succubus walks to 8 metres and stops. **Eight metres because that is the shortest Movement-shape skill range in `game/Data/WeaponSkills.csv`** — the Sword's charge and the Axe's leap — which is the same anchor the Attack Telegraphs subsection uses. A ranged enemy standing further out than the player's shortest gap-closer could not be answered by every build.

  

**It does not retreat when the player closes.** It moves at 3.5 metres per second, which matches the slowest Demonic class and loses to the other two, so kiting would produce a chase it cannot win and would waste the player's time rather than test anything. The enemy that punishes a player for standing still is the Corrupted Sentinel, which never moves at all; duplicating that on the Succubus would take the Sentinel's job.

  

#### **Its energy shield behaves exactly like the player's**

  

It is one of only two enemies in the slice with an energy shield, at 50% of its health. **Nothing about it is special**, and the five rules in section IV apply unchanged. Three of them decide how the fight goes:

  

- **Damage over time holds the shield empty**, because taking damage over time restarts the three second refill wait. Since 2026-09-18 the shield absorbs damage over time. 46 of the 56 designed Demonic skills carry `Burn=1`, so a Demonic player's burns now wear the shield down and keep it from refilling. They no longer pass through it. Since 2026-11-26 a bleed deals nothing to the Succubus while its shield stands, and only a Void Splinter reaches its health past a standing shield.
- **Magic weapons strip 10% more of it per hit** than other weapon sub-types.
- **It refills three seconds after the last damage it took.** A Succubus left alone while the player clears the Imps around it gets its shield back, which is the second reason to kill it first.

  

### **The Lich**



**The Lich is Death's caster, and it makes the player's kills come back.** The Succubus makes allies stronger; the Lich raises what the player has just killed. It is a slow skeleton that stays behind a fight, with three abilities: a bolt fired as a quick cast, a burst around it when it is reached, and a raise. The owner approved it on 2026-11-26. **It escorts one group in four on every floor of a Death dungeon, in the Succubus's place**; every other Cataclysm keeps the Succubus as its escort.



| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Raise the Fallen | Special | Summon | `Range=10; Count=3` | a 10 s cooldown | No |
| Grave Burst | Heavy | Strike | `Radius=3.0; Angle=360` | an 8 s cooldown | Yes: a circle for 1.26 s |
| Grave Bolt | Basic | Projectile | `Range=8; Radius=0.5; Speed=1200` | its 1.0 s attack interval | No: a quick cast, 0.5 s |



| Figure | Lich | Compared with |
| :-- | :-: | :-- |
| Health share | 1.60 | Corrupted Sentinel 1.30, Brute 2.20 |
| Damage share | 0.60, a bolt every 1.0 s | Succubus 0.6154 |
| Armour share | 0.50 | Succubus 0.20 |
| Critical strike | 10% for 200% | the Succubus's |
| Movement speed | 3.0 m/s | Succubus 3.5, Brute 2.5 |
| Energy shield | 30% of its health, Path of Exile 2's Desiccated Lich | Succubus 50% |
| Resistance | 25% | Gatekeeper 30% |
| Evasion | none, a judgement | Succubus 10% |



#### **Raise the Fallen**



**Up to three of the most recent deaths within 10 metres of the Lich stand up again where they fell**, each a Common of its own kind at half its health, worth nothing when it dies again. Those are the owner's terms of 2026-11-26, the ones Haunting already uses. **A death is raised at most once**, by a Lich or by a rule: a death that Undying Will, Haunting or Dead Rising got back up is not recorded for a Lich, and a death a Lich has raised is spent. It never raises a Lich, a Gatekeeper, the Cataclysm Boss, or anything already worth nothing, so nothing it raises can be raised again and it cannot loop.



**Corpses do not remain**, so the dungeon keeps its own record of the floor's deaths: what each one was, where it fell and when. The record is emptied when a floor begins and when the walk ends, and it is not saved, a judgement: a load forgets which deaths a Lich could raise, which costs the player nothing. It is kept apart from Echoes of the Past, which holds no positions and keeps the last floor's dead, and from the Necromancer's remains, which are the player's.



**It is cast only when such a death is near**, so a Lich never casts at nothing. Its 10 second cooldown is Path of Exile 2's Desiccated Lich's revive. It draws no marker, as no Summon does: it is read from the Lich's cast, and interrupting the Lich cancels it. That is the counter, with killing the Lich before the raise comes round again.



#### **Grave Burst**



**When the player comes within 3 metres, the Lich answers with a ring around itself** at 250% of its hit, after a circle on the ground for 1.26 seconds, which is 0.4 plus 3.0 over 3.5 by the wind-up rule in the Attack Telegraphs section. Its 8 second cooldown is the Brute's stomp's. It is the Lich's answer to being reached, as the mortar is the Corrupted Sentinel's, and it is area damage, so it cannot be evaded.



#### **Grave Bolt**



**Grave Bolt is the Succubus's Soulfire in a Lich's hands**: fired half a second after it decides to, with no marker, every second. Its radius is 0.5 metres, so the slowest class can step clear of it from 1.95 metres out, and its speed is the slowest player projectile's, as Soulfire's is. The Lich walks to 8 metres and holds there without kiting, for the Succubus's reasons.



#### **Its art, and what is not yet confirmed**



The owner's Lich pack has five attack clips named only `Attack1` to `Attack5`. Their lengths, root motion (off in all five) and notifies (none) were read from the asset files without the editor, and the clips were chosen by length: `Attack4`, the only one short enough for a bolt every second, for Grave Bolt; `Attack2` for Grave Burst; `Attack1` for Raise the Fallen. **Which clip is a cast and which a strike, the moment each releases, and whether the bones carry the body forward were not confirmed**; each release moment is one named constant in `ACataclysmLichCharacter`. The pack has two hit clips, not four: `Hit1` plays when the Lich is struck from the front or from behind, `Hit2` from either side. `game/docs/enemy-source-assets.md` records the clips.



### **The Hellhound**

  

**The Hellhound is the enemy that teaches a player to read a wind-up**, because its charge is the one attack in the slice that is both clearly telegraphed and severely punishing to stand in. It has two abilities: a bite it uses constantly, and a charge on a cooldown that leaves the ground on fire.

  

**It prowls until it notices somebody, and then it runs.** It roams at 2.0 metres per second, its head low. When it notices the player it freezes for a moment and throws itself forward, and 0.4 seconds later it is at its full 7.5, the fastest of all creatures. It flees at that speed too. When it has lost whom it chased it prowls again. Until 2026-12-24 it moved at 7.5 while it roamed too.

  

**Its bite lands 0.3 seconds after it begins**, as its teeth meet, and misses whoever has left its reach by then. It snaps to its left and to its right in turn.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Maul | Basic | Strike | `Radius=0.9; Angle=90; MaxTargets=1; Burn=1` | its 1.1 s attack interval | No |
| Hellrush | Movement | Movement | `Mode=Charge; Range=10; Radius=1.5; Burn=1; GroundRadius=1.5; GroundDuration=4; GroundPercent=25; Knockback=4` | a 5 s cooldown | Yes, 0.83 s wind-up |

  

#### **Its bite reaches contact and no further, so only five fit around a player**

  

0.9 metres is 0.42 for the player's body plus the Hellhound's own 0.48. Put through the ring arithmetic in the Imp's subsection above, **one rank of Hellhounds is five**, against twenty Imps. A Hellhound is more than half again as wide as an Imp, and its threat is the charge rather than the mass.

  

The Attack Telegraphs subsection calls the Imp and the Hellhound "the two swarm enemies", and that is true in the narrow sense it means there: both are excluded from telegraphing their basic attacks by their own attack speed. It does not mean they arrive in comparable numbers.

  

#### **The charge**

  

**A 5 second cooldown**, which is the Movement slot's typical cooldown in `game/Data/SkillSlots.csv`. That is what puts the charge on the telegraph rule's cooldown clock rather than its 1.1 second attack interval — which the Attack Telegraphs subsection already names the Hellhound's charge as the example of.

  

**A corridor 1.5 metres to either side.** That is the narrowest radius any player Charge-mode skill uses, Flamedart's, so the marker is a lane to step out of rather than a wall to run from. Its wind-up is `0.4 + 1.5 ÷ 3.5`, which is 0.83 seconds.

  

**Ten metres long, and that length is what makes it a charge rather than running.** During a 0.83 second wind-up the Hellhound could simply run 6.2 metres at its own 7.5 metres per second. A charge shorter than that would be strictly worse than not winding up at all. Ten is also the range three of the four player Charge-mode skills use.

  

**It cannot turn.** The lane is fixed when the wind-up starts, which is the general rule the Attack Telegraphs subsection already sets: the area does not follow the player, because an attack that tracks cannot be walked out of.

  

**The player leaves the lane when their centre leaves it.** That is how the engine measures every area — `UCataclysmTargeting` tests an actor's location against the shape — so the 1.5 metres in the wind-up formula is the whole distance to cover, not a distance plus a body.

  

**A miss punishes itself, and no separate recovery rule is needed.** The Hellhound is committed once the wind-up starts, so it runs the full ten metres whether or not anything is still there. It ends up ten metres past the player, facing away, and covering that ground again takes 1.33 seconds at its own speed before it has even turned. That is the window the telegraph buys.

  

#### **The fire trail**

  

**The trail is not a third ability.** It is the same four riders the player's Flamedart already carries — `Burn`, `GroundRadius`, `GroundDuration` and `GroundPercent` — on the charge itself, plus one that is new.

  

| Question | Answer | Where it comes from |
| :-- | :-- | :-- |
| How wide | 1.5 m to either side | the charge corridor; the trail is the lane it burned |
| How long it lasts | 4 seconds | Flamedart's `GroundDuration`, the shortest of the player charges |
| How often it deals damage | once a second | `ACataclysmGroundZone::TickSeconds`, which is already 1.0 |
| How much | a quarter of one of its bites per tick | so that standing in it for the whole 4 seconds costs exactly one bite |

  

**That figure is now data rather than prose.** It is `GroundPercent=25`, in the ability's parameters above. Issue #361 added the rider on 2026-08-14 and gave it a general rule — standing in burning ground for its whole life costs one hit of whatever left it, so the figure is 100 divided by `GroundDuration`. The Hellhound's trail already followed that rule; what changed is that all 22 player skills leaving ground now follow it too, and none of them stated anything before.

  

**The trail is worth one bite, not a second damage source.** It exists to take ground away, not to kill. A player who walks through it once loses a fraction of a hit; a player who fights inside it for its whole life loses a hit they could have avoided by moving two metres.

  

**The trail burns the player and nobody on the Hellhound's own side.** It carried `GroundHitsAllies=1` until 2026-08-20 and burned other demons and the Hellhound itself, which made it the one source of friendly fire in the game. The project owner then set a general rule -- **a creature does not burn itself or its own side** -- and this is the creature that rule was written against.

  

**What that costs, stated rather than glossed.** The old behaviour gave the player a reason to read the ground: a Hellhound whose return path crossed its own lane took its own fire, so moving along the trail rather than across it was rewarded. That is gone. What remains is a lane the player must not stand in, which is the same thing every other burning ground in the game already is. If the trail turns out to need something of its own, the lever to reach for is its duration or its damage rather than bringing friendly fire back.

  

**The trail outlives the Hellhound.** Killing it does not put the fire out, in the same way a player's burning ground is not removed when the player who left it dies. Two cases follow from rules already stated:

  

- **Killed during the wind-up**: the charge is cancelled and there is no trail, because interrupting an enemy cancels the attack.
- **Killed during the charge**: it stops where it fell, and the lane it has already burned keeps burning for the rest of its 4 seconds.

  

### **The Brute**

  

**The Brute is the enemy the anti-stun-lock rule was written for**, and it is the first thing in the game that stuns the player. It has three abilities: a swing it uses constantly, a stomp that stuns, and a rock it tears out of the ground and throws at anything standing out of reach.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Slam | Basic | Strike | `Radius=0.9; Angle=90; MaxTargets=1` | its 1.2 s attack interval | No |
| Stomp | Heavy | Strike | `Radius=3.5; Angle=360; StunSeconds=1.5; Knockback=3` | an 8 s cooldown | Yes, 1.4 s wind-up |
| Rip and Toss | Special | Projectile | `Range=10; Radius=2.1; Pierce=0; Arc=0.25` | a 12 s cooldown | Yes, 1.67 s wind-up |

  

#### **Three abilities, not five, because it is a basic mob**

  

The imported art carries animations for five: the two above, a rock throw, a second heavy smash, and two self-buffs. **The Brute takes three.** Decided by the project owner on 2026-08-07: a common enemy that opens with five abilities leaves nothing for rarity and modifiers to add, and those are where extra abilities belong. The heavy smash duplicates what the Stomp already means, and the two self-buffs contradict a role built on being slow and outmanoeuvrable.

  

#### **Rip and Toss answers standing still out of reach**

  

Its purpose is the one thing the other two cannot do. A Brute with only a Slam and a Stomp is answered by walking backwards; this is what makes that cost something.

  

**Range 10 metres is its notice radius**, so there is no distance at which the Brute is aware of the player and can do nothing.

  

**It will not throw at anything closer than 2.58 metres**, which is the marked circle's 2.1 metre radius plus the creature's own 0.48 metre body radius. That figure is derived rather than picked: below it the circle the throw marks covers the ground the Brute is standing on, which makes the throw a melee attack wearing a thrown attack's telegraph. Until 2026-08-09 the minimum was the creature's 0.9 metre melee reach, which is exactly the distance at which the two bodies touch, so it refused nothing and the Brute threw rocks at point blank.

  

**The minimum is checked when the ability is chosen, not when it lands.** The wind-up then runs for 1.67 seconds, during which a player walking at 4 metres per second can close six metres. That is deliberate: the rule for every telegraphed attack is that it arrives where it marked, so a player who walks inside the minimum range during the wind-up has dodged the throw rather than triggered a special case.

  

**Radius 2.1 metres is well under the Stomp's 3.5**, so the two markers read as different sizes, and well under the 19.6 metres its own 12 second cooldown would allow. The wind-up is not this radius's own, which would be 1 second: it is as long as the animation, 1.13 seconds to tear the rock out and 0.54 more until it leaves the hand. Until 2026-12-21 it was 1 second and the whole movement was played 1.67 times as fast as it was made (issue #416).

  

**Arc 0.25 is a shape, not a speed.** A lobbed rock follows real projectile motion, so there is no one speed to state: it is slowest at the top of its arc and fastest as it lands. What is stated is how high it rises above the straight line to where it lands, as a fraction of the distance thrown, and gravity supplies the rest. The figure is not chosen — a projectile launched at 45 degrees, the angle that throws an object furthest, reaches an apex of one quarter of its range.

  

**The flight time follows from it.** A parabola sags `g × t² ÷ 8` below the straight line between its two ends, so an arc of `0.25 × range` is in the air for `√(8 × 0.25 × range ÷ 980)` seconds: 1.43 at the full 10 metres, 0.78 at 3 metres, 0.55 at 1.5. The player's window to move is the 1.67 second wind-up plus that flight, so it runs from about 2.4 seconds at the shortest throw to 3.1 at maximum range.

  

**It is bounded by the speed ceiling.** A thrown rock should not outrun the Succubus's Soulfire at 1200 centimetres per second, the slowest projectile any player skill uses. The rock is fastest as it lands, having fallen longest: at the full 10 metre throw it arrives at 1073, under the ceiling.

  

**This row has carried three answers, and the middle one is the instructive failure.** It was `Speed=600` until 2026-08-09. The rock had been moving at a constant speed *along its path*, which is not how anything thrown moves: the steeper the path, the less ground it covered per second, so it crossed the ground early and then sank slowly onto its marker. Real projectile motion holds the *horizontal* speed constant and lets only the vertical one change.

  

The first replacement was `Flight=1.4`, a fixed flight time, on the argument that a telegraphed attack should take the same readable moment at every range. It does, and the cost is too high: gravity and a fixed time together fix the whole *vertical* part of the trajectory independently of the distance, so the rock left the hand at 570 centimetres per second straight up and rose 166 centimetres above it whether it was travelling 2 metres or 10. Every short throw was a near-vertical mortar. A constant reaction window is worth less than a lob that reads as a throw at the ranges a melee creature actually fights at. See `docs/DECISIONS.md`.

  

**A 12 second cooldown means one throw per approach, with room to spare.** The Brute crosses its own 10 metre throwing range in 3 seconds at its 3.3 metre per second chase speed, so a cooldown under that would let it throw twice on the way in and it would read as a ranged enemy rather than a bruiser with a rock. The approach time is the floor; 12 seconds was settled by play on 2026-08-09, raised from 5, and makes the throw something that happens once as the creature comes in rather than a rhythm. It is longer than the stomp's 8 deliberately: the stomp answers somebody standing next to the Brute, which is the common case, so it comes round more often.

  

#### **Being in the telegraph table's Yes column does not mean everything an enemy does is telegraphed**

  

The Attack Telegraphs subsection lists the Brute's largest telegraphed radius as 3.5 metres and puts it in the Yes column. **That says how big a marker it could draw, not that all of its attacks draw one.** Its ordinary slam reaches 0.9 metres, which is under the one-metre floor that subsection sets, so the slam gets no marker at all. Only the stomp does.

  

The rule is worth stating plainly because it applies to every enemy still to be designed: **a marker under one metre is not drawn, whatever the enemy's attack interval allows.**

  

#### **The three anti-stun-lock rules apply with the player as the target**

  

Section VI states them for a target, and a player is a target. The Brute is where that becomes concrete, and each of the three does real work here.

  

| Rule | What it does to the Brute |
| :-- | :-- |
| A hit must take at least 10% of the target's maximum health to stun | Its slam cannot stun. See below. |
| A stunned target is immune for 5 seconds | Sets the FLOOR under the stomp's cooldown, not its slot |
| A boss cannot be stunned | Not engaged; the Brute is not a boss, and the player is not one either |

  

**Its ordinary slam lands at 2.0% of the reference build's effective health, far under the threshold.** An Elite Brute at difficulty tier 8 kills the reference character in 49 hits, as the game builds it since tiers 3 to 8 were re-fitted on 2026-12-30 (0.7%, in 137 hits, from 2026-12-21). So **the slam does not stun the reference character at all**. It landed at 9.1%, in 11 hits, until 2026-12-21, just under the threshold, which was the clearest evidence the threshold rule was doing work rather than being decoration.

  

**It sat at exactly 10% until 2026-09-04**, one rounding error either side of stunning, and the flat damage reduction affix doubling for issue #1230 moved it. The reference build spends four affix slots on that stat, so its damage reduction rose from 15.95 to 23.95 and it now survives one more hit. The conclusion is unchanged and holds with more room than it did.

  

**The stomp is a Heavy-slot ability at the Heavy slot's 250%, which lands at 5.1% of the same pool.** Under the threshold, so since 2026-12-21 the stomp does not stun the reference character at tier 8 either; it stuns a character whose pool a stomp takes 10% of. It landed at 22.7%, well over twice the threshold, until then.

  

**Its cooldown is 8 seconds, and the 5 second immunity window is the floor under it rather than the figure itself.** The Heavy slot's cooldown band in `game/Data/SkillSlots.csv` was 1 to 4 seconds (a player's Heavy has had none since 2026-12-16, and uses again within a couple of seconds), and the whole band sat inside the window, so a Brute stomping on the Heavy cadence would spend most of its stomps on a player who cannot be stunned. **Any ability whose stated effect is a stun sits at least 5 seconds apart, whatever slot it is in**, and that is a slot-independent rule. The 8 seconds was settled by play on 2026-08-09, raised from the 5 it used to sit exactly on. Raising it is always legal, because a stomp arriving later than the window is refused by nothing. Going under the window is what is not.

  

**It stuns for 1.5 seconds, which is the longest any designed player skill grants** — Shield Bash's. The four skills that stun run 0.75, 0.75, 1.0 and 1.5. An enemy holding the player still for longer than the player's own best hold is the failure the whole anti-stun-lock section is written against, so that is the ceiling.

  

#### **The stomp is telegraphed against its own cooldown, and takes well under what that allows**

  

3.5 metres, so its wind-up is `0.4 + 3.5 ÷ 3.5` = 1.4 seconds.

  

**It runs on its 8 second cooldown, not on the attack interval**, which is the general rule stated above for any ability with a cooldown. That cooldown allows 12.6 metres and a 4 second wind-up, and the stomp takes far less than that deliberately. Taking the maximum is legal and it is wrong here: the design document says the Movement-skill-sized telegraph "is what makes a mini-boss or a boss feel different from a Brute". The Brute gets the walk-out kind, and a marker that large on a creature this slow is unmissable rather than dodgeable.

  

**This wording is a correction, made 2026-08-07.** It previously said the stomp took the largest marker its *attack interval* allowed, and that the 1.4 second wind-up being exactly half the 2.8 second interval was the point. Both facts were true and the reasoning was not: the stomp never ran on the attack interval. When that interval moved from 2.8 to 1.6 seconds, because 2.8 played as too slow to be a threat, the stomp did not move with it and nothing about it needed to. The same happened again on 2026-08-09 when the interval moved to 1.2.

  

**It is a ring, not a cone.** `Angle=360`, because a stomp is a shockwave at its feet and because a cone would make the answer to a Brute "stand behind it and ignore the marker" once its turn rate is halved.

  

**Walking out of it is comfortable and that is intended.** A player standing at the Brute's reach is 0.9 metres from its centre and needs to cover 2.6 metres. At the slowest class's 3.5 metres per second that takes 0.74 seconds, against the 1.0 second of walking the wind-up budgets after the reaction allowance.

  

#### **What "can be outmanoeuvred" means, in numbers**

  

Three things, and all three come from figures that already exist.

  

| | The Brute | What the player has |
| :-- | :-: | :-- |
| Movement speed | 2.5 m/s | 3.5, 4.0 and 4.6: every class outruns it by at least 40% |
| Turn rate | 180 degrees per second | circling at its reach is 223 degrees per second, in the slowest class |
| Commitment | committed once the stomp's wind-up starts | the general telegraph rule; the Brute does not cancel because you left |

  

**The turn rate is the new number and the ceiling on it is derived.** Every other enemy turns at 480 degrees per second, which is the `RotationRate` yaw `ACataclysmEnemyCharacter` gives them all. A player circling at the Brute's 0.9 metre reach sweeps 3.5 ÷ 0.9 radians per second even in the slowest Demonic class, which is 223 degrees per second. **Anything under that can be got behind by every build**, and 180 is the round figure inside it.

  

That ceiling is why the stomp is a ring. A slow-turning enemy whose only heavy attack was a cone would be answered once and never again.

  

### **The Corrupted Sentinel**

  

**The Corrupted Sentinel walks toward the player, plants and fires.** The owner, 2026-11-27, after a Horde quest dungeon: "same thing with corrupted sentinels. I thought we decided they should be able to move", and asked to choose, "Walk everywhere". That replaced this section's "never moves" and the role "Stationary ranged. Forces the player to stay mobile". **It walks at 2.5 metres per second**, slower than every class (3.5, 4.0 and 4.6), a judgement stated to the owner, so a player can always walk away from one. Once it has noticed the player it walks toward them, **stops where it has a clear shot within its bolt's 14 metres**, and fires; it walks again when the player breaks its line of sight or leaves its range. **It never retreats, and it never fires while it walks**: it stops before any cast begins. **It needs 1.65 metres of free floor behind its middle for its long body**, more for a rarer and larger one: with a wall nearer than that it walks on toward the player until it has them, and fires then, unless less floor than that lies ahead of it (2026-12-24). It is a low four-legged beast whose tail is a siege gun, 0.70 metres in radius (0.48 until it was given a body of its own on 2026-12-23), and the cracks in its body light up while its mortar loads. It has two abilities, unchanged: a bolt it fires constantly, half a second after deciding to and with no marker, and a shell it lobs over cover on a cooldown. **One the player has taken with Subjugate** follows its commander at a minion's pace, and jogs as it walks (issue #2793).

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Siege Bolt | Basic | Projectile | `Range=14; Radius=0.5; Pierce=0; Speed=1400` | its 1.0 s attack interval | No: a quick cast, 0.5 s |
| Brimstone Mortar | Special | Projectile | `Range=14; Radius=3.0; Pierce=0; Arc=0.25` | an 8 s cooldown | Yes, 1.26 s wind-up |

  

#### **Its reach is the longest in the game, because reach is the only tool it has**

  

**14 metres**. No basic attack of the player reaches farther, and Emberbolt on the wand and Hellbrand on the greatsword state `Range=14` in `game/Data/WeaponSkills.csv` too. Four skills reach 15: Death Warrant, Whisper of Madness, Quarry and Subjugate.

  

It got all of it when it could not move, and keeps it now that it walks slowly. At 2.5 metres per second it cannot catch a player who walks away, so a reach shorter than the player's longest would still mean any ranged build could stand one metre outside it and back off as it came. That is the same rule the Brute's rock throw already states from the other side: there is no distance at which an enemy is aware of the player and can do nothing.

  

**Its notice radius has to be at least 14 metres**, or the reach is unreachable. No enemy has a designed notice radius yet — the Brute's 1000 cm was set by playing — and that is a separate open question.

  

#### **Its bolt is a quick cast, and its speed was derived from the wind-up it used to have**

  

**Siege Bolt is fired half a second after the Sentinel decides to, with no marker**, as the second kind of attack in the Attack Telegraphs subsection describes. Its radius is 0.5 metres, so the slowest class can step clear of it from 2.28 metres out.

  

**What it was.** Until issue #2808 it marked a lane 2.1 metres to either side, the largest a 2.0 second interval allows, for 1.0 second — exactly half the interval, the same place the Succubus sat. The bolt went off in a blast of the same 2.1 metres where it stopped.

  

**Its speed of 1400 was derived from that wind-up and is kept, although the reason for it has gone.** The bolt had to land before the next one was marked; the wind-up took 1.0 second of the 2.0 second cycle, so the flight had the other 1.0, and fourteen metres in one second is 1400 centimetres per second, one of the ten speeds `game/Data/WeaponSkills.csv` uses. **It fires every second since 2026-11-21**, the owner's requirement that it be "a basic attack sort of thing", so at long range the next bolt is cast while the last is still in flight. The speed was not re-derived.

**Its damage per second is what it was.** Its attack interval went from 2.0 seconds to 1.0, and the coordinating session ruled its damage per second held, so its damage share went from 1.10 to 0.55: a Legendary Sentinel at tier 8 hits for 2,993 rather than 5,986, at 2,993 a second either way, as the game builds it on the last floor of a 50-floor tier 8 Cataclysm dungeon rolled on an Outpost since tiers 3 to 8 were re-fitted on 2026-12-30 (1,069 and 2,138 from 2026-12-21; 4,802 and 9,604 were written before the enemy rebalance of 2026-11-25). **Its mortar went from 150% of a hit to 300%**, so a shell is worth what it was. Infernal Brand's explosion, a Hellfire burst, Holy Repercussions' retaliation and Nothing Is Forgotten's portion read its hit and are half what they were.

  

**It is faster than the Succubus's 1200 and that is deliberate.** The 1200 figure is the ceiling on the Brute's thrown rock, which is a lob and is fastest as it lands. This is a flat bolt and is not bound by it. 1400 is still the second slowest of the ten speeds in the player skill table.

  

**The visible shot does not yet line up with the bolt leaving.** The release moment inside its firing clip has never been measured (issue #478), so the clip still plays across the whole attack interval and the half second cast was changed without it. That was ruled on 2026-11-21. **With a 1.0 second interval the clip plays at 2.40 times its authored speed**, under the 2.5 ceiling, where it played at 1.20; and the mortar's shell, which leaves 1.26 seconds after the decision, now leaves after the clip has ended.

  

#### **It does not lead the player, and cover works**

  

**The aim is fixed when the cast begins.** That is the general rule the Attack Telegraphs subsection already sets for every attack, and for a quick cast it is what makes stepping aside work: a bolt that tracks cannot be stepped around. Leading a moving target is the standard way to make a projectile land, which is exactly why this one does not do it. Until 2026-11-21 the same rule fixed the bolt's marked lane.

  

**Geometry blocks the bolt and the Sentinel does not fire without line of sight.** Path of Exile's projectiles travel until they hit an enemy or an obstacle, and Diablo IV treats an enemy shooting through a wall as a bug rather than a feature. Breaking line of sight is therefore real counterplay against this creature: **without a clear shot it does not fire, and walks toward the player instead** until it has one (since 2026-11-27; until then the game did not check, and only the bolt's flight was blocked).

  

#### **Standing on top of it is not safe, and no minimum range is needed to say so**

  

**Its bolt marked a lane until 2026-11-21**, a line of width 2 × `Radius` running out to `Range`, and a melee character standing against the Sentinel had to step out of a 4.2 metre wide lane every two seconds, which at contact range meant walking around the creature. **Since then the bolt is a quick cast with a blast 1.0 metre wide and no marker**, and closer than 2.28 metres it cannot be stepped around at all: a melee character standing against the Sentinel takes the bolt, as one standing next to a caster monster does in Path of Exile.

  

**No minimum range is needed for the bolt.** The rule that an attack must not mark the ground its own caster stands on was written for the Brute's rock, which is *lobbed* and marks a circle the creature would be standing inside. A flat bolt fired from the caster does not do that: the caster is where it starts, which is where a shooter stands.

  

**The rest of that answer is in the stat block rather than in an ability.** 2.20 armour share, an energy shield worth 35% of its health, 20% resistance and a 1.30 health share. A creature that does not retreat has to be able to take hits, and this one survives being stood on rather than preventing it.

  

#### **The mortar answers cover before it has walked round it**

  

A Sentinel that only shoots in straight lines is answered by one pillar until it has walked round it, which at 2.5 metres per second takes a while. The mortar is what keeps the pressure on in the meantime: it is lobbed, and so is not one of the shots a wall refuses it.

  

| Question | Answer | Where it comes from |
| :-- | :-- | :-- |
| How it flies | an arc of 0.25 of the distance thrown | a projectile launched at 45 degrees, the angle that throws furthest, reaches an apex of a quarter of its range |
| How long it is in the air | 1.69 s at full range | derived from the arc: `√(8 × Arc × range ÷ g)` |
| How fast it lands | 1171 cm/s | under the 1200 ceiling the Brute's rock is held to, and a lob is fastest as it lands |
| How near it will fire | 3.70 m | the marked circle's 3.0 m plus the creature's own 0.70 m body radius |
| How often | every 8 seconds | inside the Special slot's 3 to 10 second band, and eight bolts between one shell and the next (four until the bolt became a second's, 2026-11-21) |

  

**The minimum range applies to this one and not to the bolt**, because this is the case the rule was written for: below `marked radius + body radius` the creature is standing inside the circle it is about to hit, which makes the attack a melee attack wearing a thrown attack's telegraph.

  

**Its marker is 3.0 metres, and since 2026-11-21 it is the Sentinel's only marker**: the bolt, whose lane was 2.1 metres, is a quick cast that draws none, so a marker near a Sentinel is always the mortar. Its wind-up is `0.4 + 3.0 ÷ 3.5` = 1.26 seconds, well inside the 12.6 metres its 8 second cooldown would allow and nowhere near the 8 metre cap that would make it cost a Movement skill.

  

#### **What here is a judgement rather than a derivation**

  

Three things. Everything else above is read off `game/Data/WeaponSkills.csv`, `game/Data/SkillSlots.csv`, the wind-up formula in the Attack Telegraphs subsection, or the stat block in `sim/cataclysm_sim/enemy_stats.py`.

  

- **The mortar's 3.0 metre radius.** Bounded below by the bolt's 2.1 metre lane, so the two markers differed (the bolt has drawn none since 2026-11-21), and above by the 8 metre cap and by what its cooldown allows. The value inside that window is chosen, and 3.0 is the second largest radius any player Projectile uses.
- **Two abilities rather than one or three.** The Imp's subsection above argues that one ability can be a complete design, and that argument could have been made here. It was not, because nothing except the mortar answers cover.
- **The 8 second cooldown.** Inside the slot's band, and it puts eight bolts between shells since the bolt became a second's (four before), but the band is wide.

  

### **The Abyssal Warden**

  

**The Abyssal Warden is the hardest thing in the slice to hurt, and one of three melee enemies that cannot catch anybody — the others are the Gatekeeper, whose answer is a mortar, and the Brute, whose answer is a thrown rock, where this one's is a charge.** Those two facts are its whole design. It has three abilities: a swing it uses constantly, a charge that closes the gap it cannot close on foot, and a ring at its feet that is the largest telegraph in the game.

  

**As the boss of a Demonic dungeon's boss floors it fights differently**: "The bosses of the last floors" below.

  

The word melee is doing work there. The Succubus moves at 3.5 metres per second and cannot catch the fastest class either, and does not need to — it reaches 8 metres. Being unable to close only matters for a creature that has to.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Sunder | Basic | Strike | `Radius=0.9; Angle=90; MaxTargets=1` | its 2.4 s attack interval | No |
| Stampede | Movement | Movement | `Mode=Charge; Range=8; Radius=1.5; Knockback=4` | a 5 s cooldown | Yes, 0.83 s wind-up |
| Molten Roar | Ultimate | Strike | `Radius=6.5; Angle=360` | a 12 s cooldown | Yes, 2.0 s wind-up |

  

#### **What "high damage resistance" means, in numbers**

  

It is not one figure. The project owner settled that on 2026-08-09: "'High damage resistance' can be a combination of things. Enemies get layers of defense just like the player. So armor/resistances/damage reduction/etc".

  

The Abyssal Warden's layers today are the two highest in the vertical slice, and no others:

  

| Layer | The Warden | Next highest |
| :-- | :-: | :-- |
| Armour share | **3.50** | the Brute at 3.00 |
| Resistance | **35%** | the Gatekeeper at 30% |
| Evasion | 0% | — |
| Energy shield | 0% of health | — |

  

At Herald rarity on the last floor of a 50-floor Cataclysm dungeon that is 5,954 armour, worth 48.19% at tier 8, and 35% resistance: together **66.3% of a hit stopped**. The player's counter is the resistance penetration and armour penetration they already have.

  

**Two of the player's mitigation layers have no enemy equivalent, deliberately** — block chance and flat damage reduction. The reasoning is in the Enemy Stat Blocks section: an enemy's single untyped resistance already does what a flat damage reduction would do, and does it with penetration as an answer, while an enemy block chance would be the only enemy layer a player could not reduce at all. Where this creature should stop more than it does, it is given more resistance or more armor.

  

#### **Its swing is not telegraphed, and the reason differs from the Brute's**

  

A 2.4 second attack interval allows a 2.80 metre marker, comfortably over the one metre floor. **So this creature can telegraph; its ordinary swing simply does not need to**, because a 0.9 metre reach is under that floor. The Brute fails both conditions and the Warden fails only the one about its own radius.

  

**Its interval is long enough for two authored swings, and it is the only one of the seven that is.** `PrimaryAttack_LA` and `PrimaryAttack_RA` are 1.1333 seconds each, measured 2026-08-09, and 2.2667 fits inside 2.4 with a tenth of a second to spare. That is presentation rather than a second ability.

  

#### **The charge is what stops it being walked away from**

  

**It moves at 2.8 metres per second and its chase speed is 0.0.** The three Demonic classes move at 3.5, 4.0 and 4.6. It cannot catch anybody, so without a gap-closer a player walks backwards and it never fights. That is the rule the Brute's rock throw already states from the other side: there is no distance at which an enemy is aware of the player and can do nothing.

  

**Eight metres**, the shortest Movement-shape skill range in `game/Data/WeaponSkills.csv`. The shortest is the right one for the slowest creature, and it still passes the test the Hellhound's charge sets: during the 0.83 second wind-up this creature could walk 2.32 metres at its own speed, and eight metres is more than three times that.

  

**A 1.5 metre corridor**, the narrowest any player Charge-mode skill uses, so the marker is a lane to step out of rather than a wall. It leaves nothing behind — the burning lane belongs to the Hellhound, and this creature's job is to arrive.

  

**It travels at 11.43 metres per second, and that figure is a judgement rather than something this document derives.** No charge speed is stated anywhere here, and no shipped game in the genre publishes one — Path of Exile's monster charge publishes a 4 second cooldown and a 2.75 second cast time and no travel speed. The rule chosen instead is that **a charge covers its range in the length of its own animation clip**: eight metres in the 0.700 second `Stampede` clip. That is the rule every other timing in the project already follows, so the speed follows from two measured numbers rather than being picked.

  

Two things bound it from below. It has to beat the fastest class at 4.6 metres per second or the charge closes nothing, and 11.43 is two and a half times that. And it has to be far quicker than walking, or winding up is strictly worse than not — the same test the Hellhound's charge is judged by. At this creature's own 2.8 metres per second those eight metres would take 2.86 seconds, longer than its whole attack interval.

  

**A miss costs it 2.86 seconds and buys 0.70.** It is committed once the wind-up starts and runs the full eight metres whether or not anything is still there, so a player who steps out of the lane leaves it up to eight metres away facing the wrong way, and walking that back takes 2.86 seconds before it has even turned. That exchange is what the telegraph buys, and it is the same one the Hellhound's charge is written around.

  

**It hits everything it passes, once each, and does not stop on what it hits.** Hitting along the way is what separates a charge from a leap in the shape table above. Not stopping is what makes the overshoot real: a charge that halted on contact would arrive in melee range, which would be a reward for missing rather than a cost. It is stopped by the level, not by bodies.

  

**It refuses a target closer than 2.32 metres**, which is how far the creature walks during its own 0.83 second wind-up. Inside that it arrives sooner by taking a step, so charging would be strictly worse than not winding up — the rule stated for the Hellhound, applied to the minimum range rather than to the range.

  

**It repeats the Hellhound's Charge mode, and the art decided that.** A Leap was the first proposal, because a leap clears a ring of bodies where a charge meets it. Measuring the Grux pack settled it the other way: `Stampede` is a single 0.700 second clip that fits inside the 0.83 second wind-up at its authored speed, where a leap has to be stitched from five clips, which the current one-clip-at-a-time playback cannot do.

  

#### **Molten Roar is the largest telegraph in the game**

  

A ring 6.5 metres in radius at its feet, marked for 2 seconds, every 12 seconds. The Brute's stomp is 3.5 metres.

  

**It sits exactly at the cap, and that is the point of the number.** 6.5 metres is the largest marker the rules permit for a creature with a 0.48 metre body: the radius at which the slowest class still has its full 0.4 second reaction allowance and not a moment more. Nothing in the game may be larger, so this is the hardest telegraph the rules allow.

  

**It was 5.6 metres until 2026-08-09**, and it was raised because the project owner played it and reported that it was too easy to escape. Raising it only means anything because the wind-up now stops growing at 2 seconds. Before that ceiling existed a bigger ring warned for proportionally longer and was no harder at all. What the change buys, against the slowest class: the escape margin falls from 2.30 metres to 1.40, and the spare time from 0.657 seconds to 0.400 — a 39% cut in both. The warning stays at 2 seconds, so the 1.4 second roar animation still fits inside it unchanged.

  

**The geometry is now exhausted.** If it still reads as too easy, the answer cannot be more radius, because 6.5 is the ceiling. The next lever is what the attack leaves behind, and it currently leaves nothing.

  

**The 12 second cooldown is derived from how long the creature needs to kill.** A Herald Abyssal Warden kills the reference geared character in 5 hits, which at a 2.4 second interval is 12.0 seconds. A cooldown longer than that could come round zero times in a fight the player is losing. It is also the bottom of the Ultimate slot's 12-to-40 second band, and exactly five swings apart.

  

**It is the first thing in the game to use the Ultimate slot.** At that slot's 400% it lands at about four of this creature's ordinary hits, which is four fifths of what the reference geared character survives. That is the right weight for something that warns for two seconds and is avoided completely by walking out of it.

  

**It does not stun.** The Brute's stomp is the one thing in this slice that holds the player still, and a second one would spend most of its uses inside the 5 second stun immunity window.

  

#### **A bigger marker was not harder to escape, until the wind-up got a ceiling**

  

Below the ceiling the wind-up is `0.4 + Radius ÷ 3.5`, so the slowest class walks `1.4 + Radius` metres during it, while a player standing at contact has to cross `Radius − 0.9`. **The difference is 2.3 metres at every radius.** The Brute's stomp at 3.5 metres and a 5.6 metre ring give the player exactly the same margin. Under the ceiling, a marker's size says how much ground it denies and how long it warns for, and says nothing about how hard it is to avoid.

  

**Above the ceiling that stops being true, and that is the whole reason the ceiling exists.** The wind-up stops at 2 seconds, which it reaches at a radius of 5.6 metres. Past that the warning is fixed while the ground to cross keeps growing, so the margin falls one metre per metre. Molten Roar at 6.5 metres has a margin of 1.4 metres against the stomp's 2.3.

  

So the rule in one line: **up to 5.6 metres, size is ground denied; past it, size is difficulty.** The two ranges behave differently and the document should not be read as claiming otherwise.

  

#### **What here is a judgement rather than a derivation**

  

Two things. Everything else is read off `game/Data/WeaponSkills.csv`, `game/Data/SkillSlots.csv`, the wind-up formula above, the stat block in `sim/cataclysm_sim/enemy_stats.py`, or measured from the art on 2026-08-09.

  

- **Molten Roar's 6.5 metre radius.** No longer a judgement, since 2026-08-09: it is the cap, the largest marker the rules permit for a creature with a 0.48 metre body. It is bounded below by the 2.80 metres its own attack interval allows, so it is categorically different from what the creature does every 2.4 seconds. What is a judgement is the 2 second ceiling on the wind-up, from which the cap is derived.
- **Three abilities rather than two.** The Corrupted Sentinel has two. The third here is the charge, and without it the creature can be walked away from and never fought.

  

### **The Gatekeeper**

  

**The Gatekeeper is the boss, and its whole fight is the promise that two hits kill.** It kills the reference geared character in 2 hits and 6.0 seconds — the fastest of the seven — on the slowest attack interval in the slice, 3.0 seconds. So every attack it has is readable, including the ordinary one, and the fight is about never being hit rather than about trading.

  

| Ability | Phase | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-: | :-- | :-: | :-: |
| Dread Cleave | 1 | Basic | Strike | `Radius=2.0; Angle=120` | its 3.0 s attack interval | Yes, 0.97 s wind-up |
| Soulfall | 1 | Special | Projectile | `Range=14; Radius=3.0; Pierce=0; Arc=0.25; Burn=1; GroundRadius=3.0; GroundDuration=10; GroundPercent=10` | a 10 s cooldown | Yes, 1.26 s wind-up |
| Call the Damned | 2 | Special | Summon | `Range=4; Radius=2; Count=3; MaxActive=6` | a 10 s cooldown | No |
| Soul Harvest | 3 | Ultimate | Strike | `Radius=6.5; Angle=360` | a 20 s cooldown | Yes, 2.0 s wind-up |

  

#### **Three phases, on health, adding and never taking away**

  

**Phase 2 begins at 60% health and phase 3 at 30%.** The bands are 40, 30 and 30 percent of the bar: a long opening that teaches the base kit, then two additions. Each phase adds exactly one ability and removes nothing, so the last third of the fight is everything at once — which is what the Attack Telegraphs subsection already promises when it says phases can stack area attacks.

  

**The stat block does not change per phase, and that is the genre's answer as well as this design's.** Research across ten bosses in Path of Exile 1 and 2 and Last Epoch, recorded in `docs/DECISIONS.md`, found not one that gains damage, armour, attack speed or critical strike at a transition. Escalation is adding a named ability or using one more often. So a phase owns only which abilities are in the rotation, and the two-layer rule — rarity scales magnitude, archetype sets behaviour — is untouched by the boss having phases.

  

**A transition is brief and partial, never a stop.** At each threshold the creature channels its soul-siphon animation for about 2 seconds and takes 90% reduced damage while it plays. It stays killable and it stays interruptible by nothing — a boss cannot be stunned. Last Epoch shipped full invulnerability windows and removed them after player backlash; the lesson is recorded with the research. Health is not reset or refilled at any transition.

  

#### **Dread Cleave is the only telegraphed basic attack**

  

A hammer sweep across a 120 degree cone, 2 metres out, warned for 0.97 seconds, every 3.0 seconds. **One of the seven enemies telegraphs its ordinary attack, and this is it.** From 2026-08-21 to 2026-11-21 there were three: the Corrupted Sentinel's Siege Bolt and the Succubus's Soulfire were marked too, and both became quick casts with no marker under issue #2808. Of the four that go unmarked, the Abyssal Warden's Sunder, the Brute's Slam and the Hellhound's Maul all reach 0.9 metres, under the 1 metre marker floor; the Imp's Rend reaches 1.32 metres and is over that floor, and goes unmarked instead because its 0.9 second attack interval allows a marker of only 0.17 metres. This one is drawn because a hit that takes half the player's survivable damage cannot arrive unannounced. Its 2.0 metre radius is a judgement bounded twice — above the 1 metre floor, below the 3.85 metres its own interval would allow — so the basic swing stays visibly smaller than anything on a cooldown. **It has no target cap, and neither do the two quick casts**: this is the one ordinary attack that marks an area, and an area attack hits what is standing in it; a quick cast's bolt goes off in a blast where it stops, which hits what is standing in that. The four contact swings each state `MaxTargets=1`.

  

#### **Soulfall is how a boss that cannot walk anybody down fights at range**

  

The Gatekeeper moves at 3.0 metres per second against classes at 3.5, 4.0 and 4.6: like the Abyssal Warden it can never catch anybody on foot. The Warden's answer is a charge. Giving the boss the same answer would make it a bigger Warden, so its answer is the Corrupted Sentinel's instead: a lobbed mortar, `Range=14` and `Arc=0.25` exactly as the Sentinel's, bursting 3 metres in radius where it lands, marked at the landing circle for 1.26 seconds.

  

**What it leaves behind is the arena changing.** The burst leaves burning ground the same 3 metres in radius for 10 seconds — equal to its cooldown, so in steady state one patch is always on the floor and standing ground is lost one circle at a time. That is the persistence lever the genre research found real bosses use, and it is the Hellhound's existing riders (`Burn`, `GroundRadius`, `GroundDuration`) rather than a new mechanic. **It burns the player and nobody on the Gatekeeper's own side.** It carried `GroundHitsAllies=1` until 2026-08-20, so the summons of phase 2 burned in it and kiting them through the fire was intended counterplay; the project owner's rule that a creature does not burn itself or its own side removes that. **Phase 2 is cheaper for the boss than it was**, because its summons no longer have a cost attached. If phase 2 turns out too strong, the first lever is the summon's own cap of 6 or its 10 second cooldown rather than the burning ground.

  

#### **Call the Damned is the first use of the Summon shape**

  

From phase 2, it drives its hammer down and 3 Imps claw out of the ground within 4 metres, to a cap of 6 alive. **Clawing out takes an Imp 0.9 seconds, in which it does nothing and can be struck**; the Imps of Grave Tide, which rise from the ground too, come the same way. The Imp is the slice's swarm enemy and arrives here unchanged — a boss is built from the vocabulary the other six establish, not from new creatures. A Summon draws no marker and is answered by killing the adds; the cap makes killing them worth it, because dead Imps are only replaced on the next cast, 10 seconds later. **A called Imp has the health and attack damage the floor builds an Imp with, counts as one of the floor's creatures, and pays no experience and no loot** (issues #3040 and #3051, 2026-12-21); it never keeps the floor uncleared or the stairs shut.

  

#### **Soul Harvest is the Warden's ring at a boss's weight**

  

From phase 3, the ground erupts in a ring 6.5 metres in radius at its feet, marked for 2.0 seconds, every 20 seconds. The radius is the cap — the largest marker the rules permit, identical to Molten Roar and for the same reason: a boss finale should be the hardest legal telegraph, and the cap is what hardest-legal means. **At the Ultimate slot's 400% it kills from full health**: four of this creature's ordinary hits against a character who survives two. That is designed, not incidental — the genre's rule for a long-telegraph boss ultimate is that standing in it is death and the 2 second warning is the answer. The 20 second cooldown sits inside the Ultimate slot's 12-to-40 band, above the Warden's 12, because this creature kills in 6 seconds and a shorter cooldown would put a second ring inside almost every fight the player is already losing.

  

#### **What here is a judgement rather than a derivation**

  

- **The phase thresholds, 60% and 30%.** The shape — a long opening band, then additions — is the genre's, but the exact figures are a judgement: the genre's own numbers are community-derived, not developer-published, and vary per boss.
- **Dread Cleave's 2.0 metre radius**, bounded by the 1 metre floor and the 3.85 metre interval allowance.
- **Soul Harvest's 20 second cooldown**, inside the Ultimate band and above the Warden's 12 for the reason its subsection gives.
- **Three phases rather than two.** The research supports either; three is chosen because the design document promises "each phase introduces new mechanics", plural, and two phases introduce one.

Everything else is reused: Soulfall's figures are the Sentinel's mortar's, the ground riders are the Hellhound's, the summons are Imps, and the ring is the Warden's at a longer cooldown.

  

### **The Wraith**

  

**The Wraith is Death's first creature of its own, and it is the enemy that cannot be walked away from.** A hooded scythe ghost that hunts in threes, it replaces the Hellhound in Death dungeons, as the project owner ruled on 2026-11-26 ("I'm happy with those enemy designs"). It closes on the player by dashing straight through them and swinging from the other side, and it answers a player standing just out of its reach by pulling them in. It has no armour and 13% evasion, so it avoids about one direct attack in eight; area damage, which evasion cannot avoid, always lands on it. Its evasion was 30%, the highest of any creature, until the project owner said on 2026-12-18 that wraiths evaded attacks far too often and asked for a cut of 50 to 60 per cent. The Imp (25%), the Hellhound and the Diver (20%), and the Archer and the Legionary (15%) now all evade more often than the Wraith.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Reap | Basic | Strike | `Radius=1.6; Angle=120; MaxTargets=3` | its 1.25 s attack interval | No |
| Phase Dash | Movement | Movement | `Mode=Charge; Range=8; Radius=1.0` | a 5 s cooldown | Yes, 0.69 s wind-up |
| Soul Grab | Special | Strike | `Radius=4.0; Angle=360; ForcedMovement=Pull` | a 10 s cooldown | Yes, 1.54 s wind-up |

  

#### **Reap swings faster than the design first said, so it stays unmarked**

The scythe reaches 1.6 metres in a 120 degree arc and catches up to three. The design approved on 2026-11-26 gave it a 1.6 second interval, and by the rule in the Attack Telegraphs subsection a 1.6 second cycle allows a 1.4 metre marker, so a swing of that reach would have had to be marked. It swings every 1.25 seconds instead, at the same damage per second: 0.9375 of the base share a swing rather than 1.20. At 1.25 seconds the largest marker is 0.8 metres, under the floor, so the swing goes unmarked as the design meant. **A judgement.**

  

#### **Phase Dash goes through the player, not into them**

It dashes 8 metres along a straight lane marked 1.0 metre in radius, passing through creatures but stopping at walls, and hits what it crosses once at the Movement slot's 100%, with no shove. It uses the dash when the player is between 4 and 8 metres away, so the run ends behind the player and the next swing comes from the side they were backing towards. The design table gave the lane half that radius; a marker under a metre is not a telegraph, so the lane is the smallest marker the rules allow. **A judgement.** The dash is ready every 5 seconds, the Movement slot's cooldown and the Hellhound's.

  

#### **Soul Grab pulls a player who stands just out of reach**

A ring of grasping hands 4 metres in radius round the Wraith, marked for 1.54 seconds. Whoever is still inside when it lands takes the Special slot's 150% and is pulled to the Wraith's side. It covers the ground between Reap's reach and the dash's shortest run, so a player at any distance has something coming; and because it is marked, it can always be walked out of. Soul Grab is ready every 10 seconds, the top of the Special slot's band. The owner made Soul Grab the third ability on 2026-11-26 and left its effect to be designed: **this effect is a judgement.**

  

### **The Unburied**

**The Unburied are Death's swarm, ten together.** The project owner agreed to them on 2026-12-24. Each is the upper half of a dried corpse in a torn burial cloth, with a sack tied over its head, that drags itself along on long arms. The Imps run at the player from the front; these come up on all sides. **Since 2026-12-31 they have their own body and take the ten Imps' group in a Death dungeon** (`bTheUnburiedIsPlaced`). Their figures come out of `sim/analyse_six_new_creatures.py`, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Comes Up | Heavy | Strike | `Radius=1.5; Angle=360` | a 2 s cooldown | Yes: a circle for 1.0 s |
| Claw | Basic | Strike | `Radius=1.2; Angle=90; MaxTargets=1` | its 1.1 s attack interval | No |

#### **It comes under the ground**

It runs at 5 metres a second as a low heap of black earth, and the heap can be struck. From 5 metres away the heap goes flat, and a circle 1.5 metres in radius is marked beside the player, its middle 1.25 metres from theirs. A second later it bursts out there and strikes everybody in the circle for 100% of its damage. In that second nothing new strikes it, and what is already on it goes on. At most three come up at once round one body, each on a side of its own, so that there is always a way out between them; the others wait as heaps.

A heap that is stunned, pinned, pulled or thrown comes up where it is, without its blow. The player's minions do not go after one while it is deep, even one they were ordered onto.

#### **Once it is up it is slow**

On its arms it crawls at 1.5 metres a second and claws at whoever is within 1.2 metres. When whom it wants is more than 4 metres away for half a second, it goes under again.

### **The Pallbearer**

**The Pallbearer is Death's heavy fighter, two together.** The project owner agreed to him on 2026-12-24. He is a broad dead man in rusted iron bands, his face wrapped in black cloth, and he carries a coffin on chains on his back. Two take the two Brutes' group in a Death dungeon, since 2026-12-30 (`bThePallbearerIsPlaced`). His figures come out of `sim/analyse_six_new_creatures.py`, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Coffin Blow | Heavy | Strike | `Radius=0.7` | a 6 s cooldown | Yes: a lane for 1.2 s |
| Fist | Basic | Strike | `Radius=1.3; Angle=90; MaxTargets=1` | his 1.8 s attack interval | No |

#### **While he carries the coffin he takes half**

As long as the coffin is on his back he takes half of every blow, from whichever side it comes. He marks a lane 4 metres long and 1.4 metres wide towards the player, and 1.2 seconds later the coffin comes down on it and strikes everybody there for 250% of his damage. Then it lies on the floor for 2 seconds, and he lifts it in 0.9. From the moment it strikes until it is on his back again he stands still, begins nothing and takes all of every blow. He does this every 6 seconds. The player makes him strike, steps aside and hits then. He swings the coffin up to 4.5 metres, so under anything lower he does not begin the blow and uses his fist.

Between those blows he pushes whoever stands before him with his forearm. He walks at 2.8 metres a second and turns at 180 degrees a second, as slowly as the Brute.

### **The Nailer**

**The Nailer is Death's far shooter, one alone.** The project owner agreed to him on 2026-12-24. He is a tall, thin corpse wrapped in rusted chain, with coffin nails through his arms and shoulders. He walks stiffly, stops to throw and never runs away. One takes the Corrupted Sentinel's place in a Death dungeon, since 2026-12-30 (`bTheNailerIsPlaced`). His figures come out of `sim/analyse_six_new_creatures.py`, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Coffin Nails | Basic | Strike | `Radius=1; Angle=360` | his 6.5 s attack interval, counted from the first nail | Yes: a circle for each, 0.8 s |
| Chains | Special | Strike | `Radius=2; Angle=360` | the third nail | Yes: the triangle, 1.3 s |

#### **Three nails, and the ground between them**

He throws from up to 14 metres and must see whom he throws at. In one movement three nails come down, 0.8, 1.4 and 2.0 seconds after it begins, each in a marked circle 1 metre in radius and each for 150% of his damage. The first stands where the player stood. The other two stand 3.5 metres from it and from each other, on the side the player is walking to, or on any side when they stand still, and always where the floor is free.

Then the triangle between them is marked. He holds a chain from each nail in his fists and pulls the three tight, and 1.3 seconds after the last nail chains jump from nail to nail. Whoever is still inside is struck for 300% of his damage and dragged to its middle, and the nails are gone. For 4 seconds after that he throws nothing. A stun or his death ends the movement and takes the nails away.

**One triangle at a time on a floor.** Another Nailer waits with his nails until the first is done. Where a triangle finds no room he throws his three nails, no chains come, and the nails stay in the floor for 8 seconds.

### **The Walking Grave**

**The Walking Grave is Death's large one, one alone.** The project owner agreed to it on 2026-12-24. It is a hill of black earth twice as tall as the player, with leaning gravestones on its back and coffins in its sides, and many dead arms carry it. **Since 2026-12-31 it has its own body and one takes the Abyssal Warden's place in a Death dungeon** (`bTheWalkingGraveIsPlaced`), from the second floor down, so that the player meets the Unburied before the thing that carries them. It stands only where at least 4 metres are free on every side of it; where its group has no such place, a Pallbearer stands there alone. That is asked for the floor's own groups only: one that a dungeon rule adds or brings back may stand in a passage. It is 2.9 metres wide and grows with its rarity to 1.2 times that and no further. Its figures come out of `sim/analyse_six_new_creatures.py`, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Falls Forward | Heavy | Strike | `Radius=4; Angle=360` | a 7 s cooldown | Yes: a circle for 1.6 s |
| Open Grave | Special | Strike | `Radius=0.7` | a 10 s cooldown | Yes: a lane for 1.3 s |

#### **It carries what the player must fight**

It walks at 2 metres a second, slower than every class. When somebody is within 5 metres it throws its whole weight on the ground before it: a circle 4 metres in radius, whose middle lies 1 metre ahead of its own, for 300% of its damage. It needs 1.2 seconds to get up. When somebody is within 8 metres the earth tears open toward them in a lane 8 metres long and 1.4 metres wide, and hands strike out of it for 200%.

At three quarters, half and one quarter of its health a coffin falls off. It falls for 0.8 seconds, then two Unburied climb out of it, one over each side, in 1 second, on their arms and not as heaps, and do nothing until they stand. They are worth nothing. A blow that passes two marks throws off two coffins, and what is killed throws off no more. The player kills it quickly, or fights what it carries.

### **The Shieldbearer**

  

**The Shieldbearer is War's shield line, and the first of War's creatures of its own.** It wears Paragon's Terra. The War creatures proposal (`docs/Proposal_War_Creatures.md`, with the owner's rulings of 2026-12-06) builds War's dungeons from squads: a line of Shieldbearers, Archers behind it and a Legionary at either end. Squads, their formation and their leader's orders are later slices. Slice 1a, on 2026-12-10, gives the Shieldbearer, the Archer and the Legionary their bodies and their own attacks, and places none of them on a floor yet. **Every figure in these three subsections is a judgement**, by analogy to an existing creature, accepted by the coordinating session as a tuning constant to be moved by play.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Axe Swing | Basic | Strike | `Radius=0.9; Angle=90; MaxTargets=1` | its 1.4 s attack interval | No |
| Wide Swing | Heavy | Strike | `Radius=2.5; Angle=180` | an 8 s cooldown | Yes, 1.11 s wind-up |

  

#### **It is built like the Brute and hits for less**

Its health is twice the base share and its armour three times, the Brute's armour, and its damage is 1.2 of the base share against the Brute's 1.75: the front of a squad is there to be got round, not to kill. It swings its axe at contact reach, one target at a time, and the swing is unmarked because its reach is under the one metre floor of the telegraph rules. It walks as fast as the fastest class, so it cannot be walked away from; a line that holds its ground and moves at its squad's pace belongs to the formation slice.

  

#### **The wide swing is its answer to being reached**

A half circle 2.5 metres deep in front of it, marked for 1.11 seconds, catches everything inside it at the Heavy slot's 200%. It is the proposal's "wide swing, marked before it lands", Terra's `Q_swing_B`. It is ready every 8 seconds, the cooldown of the Brute's stomp and the Lich's ring.

  

### **The Archer**

  

**The Archer stands behind the shield line and shoots.** It wears Paragon's Sparrow. It has no armour to speak of and dies when it is reached, the Succubus's build without her shield.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Arrow | Basic | Projectile | `Range=10; Radius=0.4; Speed=1500` | its 1.0 s attack interval | No, a quick cast |

  

#### **An arrow every second, with no marker**

It walks to 10 metres from the player and stops, as the Succubus stops at hers, and looses an arrow every second. That is further than the casters' 8 metres, because a bow outranges a spell, and under the Corrupted Sentinel's 14. The arrow is a quick cast, as the Succubus's Soulfire and the Lich's Grave Bolt are: half a second after it decides to shoot, with nothing on the ground, so the arrow in flight is the warning. It flies faster than either of their bolts, and the slowest class can still step clear of it from about 2 metres out. The Archers' volley, a marked rain of arrows, is an order the squad's leader gives, and comes with the orders slice.

  

### **The Legionary**

  

**The Legionary is War's flanker.** It wears Paragon's Feng Mao. It is the Hellhound's build: quick, light, and dangerous when it closes the gap.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Sword Cut | Basic | Strike | `Radius=1.2; Angle=90; MaxTargets=1` | its 1.0 s attack interval | No |
| Lunge | Movement | Movement | `Mode=Charge; Range=6; Radius=1.0` | a 6 s cooldown | Yes, 0.69 s wind-up |

  

#### **A quick sword, and a lunge onto the player**

It cuts at a sword's reach every second, one target at a time, unmarked. When the player is further off than it could walk during the lunge's wind-up and within the lunge's reach, it lunges 6 metres along a straight lane marked 1.0 metre in radius, the smallest marker the telegraph rules allow, as the Wraith's dash. It goes through what it crosses, hitting each once at the Movement slot's 100%, and shoves nothing. The lunge is ready every 6 seconds, a little rarer than the Hellhound's rush from a creature that also cuts every second. The proposal's trigger for the lunge, a player standing still in front of the line, needs squads and comes with them.

  

### **The Gunner**

  

**The Gunner is the gun behind War's shield line.** It wears Paragon's Murdock. Slice 1b of the War creatures plan, on 2026-12-10, gives the Gunner, the Diver and the Centurion their bodies and their own attacks, and, as slice 1a did for the first three, places none of them on a floor yet. **Every figure in these three subsections is a judgement**, by analogy to an existing creature, accepted by the coordinating session as a tuning constant to be moved by play.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| The Eleven | Heavy | Projectile | `Range=14; Radius=1.0; Speed=3000` | an 8 s cooldown | Yes, 0.80 s wind-up |
| Spread Shot | Basic | Projectile | `Range=6; Radius=0.4; Speed=1500; Count=3` | its 1.5 s attack interval | No, a quick cast |

  

#### **A spread at close range, and a long shot down a lane**

It walks to 6 metres from the player and fires its spread shot every 1.5 seconds: three pellets in a fan, 15 degrees apart, each at 40%. Close in, all three land; at 6 metres the outer two pass either side of the player and one does. The spread shot is a quick cast, as the Archer's arrow is, with nothing on the ground. Every 8 seconds, from as far as 14 metres, it fires The Eleven instead: a lane 1 metre either side of the line to where the player stood, marked for 0.80 seconds, as long as its animation takes to the shot, then a shot at 30 metres a second down that lane at the Heavy slot's 200%. The shot pierces, so what it hits is the lane that was marked. Its barrier, Murdock's shield, is a slice of its own: it needs an object with health that stops shots from either side and is walked round.

  

### **The Diver**

  

**The Diver is War's winged flanker.** It wears Paragon's Serath. It is a lighter Legionary, with less health and armour and more evasion, and its answer to distance is to fly over it.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Dive | Movement | Movement | `Mode=Leap; Range=8; Radius=2.5` | an 8 s cooldown | Yes, 1.11 s wind-up |
| Wing Flap | Special | Strike | `Radius=2.0; Knockback=4` | an 8 s cooldown | Yes, 0.97 s wind-up |
| Blade Cut | Basic | Strike | `Radius=1.2; Angle=90; MaxTargets=1` | its 1.1 s attack interval | No |

  

#### **It dives onto where the player stood**

When the player is further off than it could walk during the dive's wind-up and within 8 metres, it rises, and a circle 2.5 metres in radius is marked where the player stood. For the 1.11 seconds it is in the air it cannot be hit, as ruled on 2026-12-06 ("only after it lands"). Then it comes down inside the circle and strikes everything in it at the Movement slot's 100%. The circle is drawn by the Diver itself rather than by its brain, because its brain marks a movement ability as a lane, and a dive lands rather than runs. The proposal's trigger, a dive onto a player who has stood still, needs squads and comes with them.

  

#### **A wing flap that pushes, and two blades**

When the player is within 2 metres it beats its wings: a circle 2 metres round it, marked for 0.97 seconds, that hits at 100% and pushes everything it hits 4 metres away, the Abyssal Warden's shove. A player immune to being knocked back is hit and not moved, as every shove in the game is refused. Otherwise it cuts with its blades at 1.2 metres every 1.1 seconds, one target at a time, unmarked.

  

### **The Centurion**

  

**The Centurion leads a War squad.** It wears Paragon's Kwang. The proposal names it the Champion; it was renamed on 2026-12-10 because Champions is already a dungeon modifier. It is built heavier than the Shieldbearer in health, lighter in armour, and hits the hardest of War's six.

**On a War floor with a boss, the boss is a Centurion at the Boss rung, called the Champion on its bar, and a squad guards it.** Since 2026-12-12 (War creature squads slice S2), every War floor whose brief puts a boss at the exit stands the Champion where every other Cataclysm stands its own boss, on the stairs in the boss room, and fills the room's free cells nearest it with a whole squad of the rarity a squad draws, its own Centurion leading it one rung up. The squad counts toward the floor's creatures, so the floor's other squads are fewer by it. A Horde's last wave brings the Champion and its guard's leader with half its members, rounded up, as a wave halves any squad. Its attacks are the Centurion's and, since 2026-12-23, the Champion's own two ("The bosses of the last floors" below), and it drops and seals the stairs as every floor's boss does. War's Cataclysm boss arena is the Warlord's and has no Champion. The coordinating session's rulings of 2026-12-12 in `docs/DECISIONS.md`.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Return to the Sword | Movement | Movement | `Mode=Recall; Range=10; Radius=2.0` | a 5 s cooldown | Yes, 0.97 s wind-up |
| Sword Throw | Special | Projectile | `Range=10; Radius=2.0; Arc=0.25` | a 10 s cooldown | Yes, 0.97 s wind-up |
| Greatsword Swing | Basic | Strike | `Radius=0.9; Angle=90; MaxTargets=1` | its 1.6 s attack interval | No |

  

#### **It throws its sword and appears where it lands**

While it holds its sword and the player is between 2.48 and 10 metres away, it throws it: a lob onto a circle 2 metres in radius marked where the player stood, at 150%. The sword stays in the ground where it lands for 8 seconds. While it is there and the player is within 10 metres, the Centurion can return to it: a circle 2 metres round the sword is marked for 0.97 seconds, then the Centurion appears at the sword and strikes everything in the circle at 100%, and has its sword back. A sword never returned to is gone after its 8 seconds, and the Centurion can throw again. It never throws closer than 2.48 metres, the circle's radius and its own body, so the circle never covers the ground it stands on. No sword is drawn in the ground yet: the proposal's prop needs a mesh nobody has chosen.

  

#### **A greatsword at contact**

It swings its greatsword at contact reach every 1.6 seconds, one target at a time, unmarked, through four swings in turn. It walks as fast as the fastest class, so it cannot be walked away from, for the reason the Shieldbearer does. The squad's orders are a later slice.

  

### **The Rift Duelist**

  

**The Rift Duelist is the Void's first creature of its own, and its flanker.** It wears the owner's Alien5Remake pack, a thin figure with a sword in each hand. Since 2026-12-21 a Void dungeon has it where the others have the Hellhound, in groups of three, and besides the Void's own Voidling (below) the Demonic creatures fill the rest, as the Void plan the project owner approved that day says. It is built as light as the Diver: what keeps it alive is that it is seldom in front of the player. Every figure in this subsection is a judgement, to be moved by play; `docs/DECISIONS.md`, 2026-12-21, says what was read about shipped games and what they did not settle.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Twin Cut | Movement | Movement | `Mode=Leap; Range=6; Radius=2.0; Duration=0.5; Interval=0.5` | a 6 s cooldown | Yes, 0.97 s wind-up |
| Quick Cut | Basic | Strike | `Radius=1.2; Angle=90; MaxTargets=1` | its 1.2 s attack interval | No |

  

#### **It runs round to the player's side first**

When its Twin Cut is ready and the player is within 6 metres and facing it, it does not come straight in. It runs round the player, 4 metres out, toward the side it is already nearer to, and attacks once it is 70 degrees or more from the way they face. It circles for at most 2 seconds: a player who keeps turning to face it is attacked from in front when that time is up, so turning costs the creature its side and never its attack. The player's body faces the way they walk, and the way they aim when they use a skill, so what they do is what opens their side.

  

#### **It rolls in and strikes twice**

A circle 2 metres in radius is marked for 0.97 seconds where the player stood. The creature rolls to within a metre of its middle, harming nobody on the way, and as the marking ends it cuts everything in the circle with one sword. Half a second later it cuts everything in the same circle with the other, and the circle stays marked until it has. Each cut deals 60% of its attack, so a player who stands in both takes 120% where one Movement blow deals 100%, and a player who walks out after the first takes 60%. It is a circle and not an arc in front of the creature, because it may arrive on any side of the player. After the second cut it stands still for half a second, which is the player's opening. The Twin Cut is ready again every 6 seconds.

**It cuts only what it has reached.** A roll that a wall, a pin or a pit stops short leaves it outside its own circle, and then neither cut happens and the circle goes. A stun or fear between the two cuts takes the second one away, and so does a shove or a pull that has it outside its circle when the second is due.

  

#### **A cut and a low kick**

Between its Twin Cuts it cuts with one sword and kicks low, in turn, at 1.2 metres every 1.2 seconds, one target at a time, unmarked. It runs faster than every class, so it cannot be walked away from: a flanker that can be outrun is no flanker.

  

### **The Voidling**

  

**The Voidling is the Void's second creature of its own: small, fast, and it clings.** It wears eight bodies of our own, black, wet and full of teeth and tentacles, each Voidling the next. The Void plan the project owner approved on 2026-12-21 names it ("a small voidling"), and since that day a Void dungeon's floors place voidlings three together, as often as any other kind of group and in no other kind's place. Until then the only voidlings were those the dungeon modifier Void Parasite leaves where the player kills, and each of them was an Imp with a mark on it. They are this creature now, and what follows holds for every voidling, wherever it came from. It has the Imp's health, damage, speed and evasion, as a voidling has had since 2026-09-25. `docs/DECISIONS.md`, 2026-12-21, says which of the rules here are the coordinating session's rulings, which are judgements, and what was read about shipped games. Every figure is there to be moved by play.

  

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Gnaw | Basic | Strike | `Radius=1.32; Angle=90; MaxTargets=1` | its 0.9 s attack interval | No |

  

#### **It runs at the player and clings**

Within 1.5 metres of the player it leaves the floor and clings to them. Each one that clings takes 6% of the player's damage, resistances and movement speed. Five at most cling: while five do, every other voidling stays on the floor and attacks the player like any other enemy, and when more are ready than places are free, the nearest take them (the project owner, 2026-12-25). One that has begun a blow lands it before it clings. One that clings did not die, so it pays no experience and drops nothing, whatever its rarity. Killing it before it arrives is the first answer to it, and it has as little health as an Imp. Stopping it is the second: a voidling that is stunned or frozen does not cling, nor does one that flees in fear, for as long as that lasts. Nor does one that fights for the player.

  

#### **Light takes them off**

Standing in a light takes every one of them off at once, and the light stays where it is. No voidling clings to a player who stands in one: it attacks instead, until the player steps out. A Void dungeon's floor has three, each a circle 3 metres in radius, at least 20 metres from the entrance and from one another, and one more at the stairs where a boss stands. The dungeon modifier Void Parasite brings a light of its own, and a floor with it has that single one instead. A Cataclysm's arena has none. While any voidling clings, the panel of the floor's modifiers says how many and what they take, and while the nearest light is off the screen an arrow at the screen's edge points to it. They let go when the floor ends.

A light is a beam of searing light that comes down from above and is seen from afar: a thin, nearly white line in a wide, faint shaft. Where it stands the stone is seared pale, and its light lies on the floor exactly as far as it takes voidlings off. The beam only adds light, and its bright line begins over a creature's head, so it hides nobody who stands in it. The project owner, 2026-12-26, after playing: "The "light" you use to cleanse yourself of the voidling debuffs are like impact spots on the ground with yellow in the cracks. I think we should make them actual beams of searing light, so they're more obvious." What a light does is unchanged.

#### **Those in the Dark: chasms that are seen and pull, and a dark floor in fog**

A floor with this dungeon modifier has chasms. Each is seen as a hole in the floor 4 metres wide: a torn edge, the floor's own stone broken through, walls that are lost in the dark, and dark violet mist far below. The hole that is seen never reaches past the place that falls. A chasm pulls a player within 8 metres of its middle toward it, in every frame and faster the nearer: at 3.5 metres a second where it begins, which is the pull of Death's boss, growing evenly to 6 metres a second at the hole's edge. A character walks 4 metres a second, so on foot they get out only from further than 6.8 metres, and with 30% more movement speed from further than 3.9; nearer, a movement skill is the way out. Nothing pulls while a movement skill carries the player, and nothing pulls through a wall. The pull moves the body and does not turn it, so a player who attacks inside it goes on facing their aim. As far as it pulls, shadow and dust run toward the hole in streaks. Only the player is pulled, as only the player falls; an immunity to crowd control stops the pull and resistance to it shortens it; after the floor's one fall nothing pulls. One chasm stands for every 60 walkable cells, no two nearer than 20 metres, none within 12 metres of the stairs or 20 of the entrance, and none where the way across the floor would have to pass within 6 metres of it; no obstacle or solid thing that comes later may leave only such a way either. The project owner, 2026-12-26: "The void dungeon modifier that places chasms you can fall into, you can't see the chasms?" and "give the chasms a significant gravitational pull if the player is within 8 meters. Significant meaning most players will need to use a movement ability to get out of the pull. I think the pull of the death boss is a good start."

The floor a fall leads to lies in thick, deep purple fog beyond the 10 metres the player sees there, in billows 3 to 6 metres large that roll slowly; its edge is uneven and wisps reach 3 metres into the clear ground, at knee height, with a thin veil over that ground. Red warnings and effects are seen through it, and nothing nearer than 3 metres is under more than that veil. A dungeon modifier that chooses one of the floor's own creatures by rank, The Plaguebearer or Blood Bond, takes a Herald there. Every enemy placed on the dark floor is a Herald, the floor's own and those a floor rule adds while it is played; a boss keeps its rung, and a guide or an ally of the player is as it was. What dies there drops twice as much (gear, materials and gems; gold and experience as elsewhere). The project owner, 2026-12-26: "there's no atmosphere, it seems like you can see the entire floor until enemies just start appearing out of nowhere. I'm thinking it should be like really thick, deeeep purple fog. Also, every enemy in there should be a Herald and we should increase the loot drops by a significant amount." Twice is the coordinating work's choice of that amount; `docs/DECISIONS.md`, 2026-12-30, says why. (Until 2026-12-30 a chasm was marked with faint rings and pulled nobody, the dark floor had no fog, and its creatures stood one rung higher than drawn.)

  

#### **A gnaw when it does not cling**

It bites the player while five cling already or while the player stands in a light, and it bites the player's minions at any time: a quick swipe at 1.32 metres every 0.9 seconds, one target at a time, unmarked.

  

### **The Angler**

**The Angler is the Void's caster, and it pulls the player into company.** The project owner agreed to it on 2026-12-23. It is tall, thin and bent, black and wet, with one closed eye for a face and one arm far too long, from which threads hang. **It escorts one group in four on every floor of a Void dungeon, in the Succubus's place.** It has had a body of its own since 2026-12-24. Its damage each second is a third below the Succubus's, which is the price of its pull; every figure here is a judgement, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Pull | Special | Strike | `Radius=5.0; Angle=360` | a 10 s cooldown | Yes: a circle for 1.3 s |
| Bolt | Basic | Projectile | `Range=8; Radius=0.5; Speed=1200` | its 1.5 s attack interval | No: a quick cast, 0.5 s |

#### **It drags the player to the nearest group**

It marks a circle 5 metres in radius for 1.3 seconds, whose middle lies between the player and the nearest group of creatures, so that the player stands a step inside the edge and can walk out of it. Whoever is still in the circle when the warning ends takes one hit and is dragged to the middle in 0.4 seconds. **Black threads as thick as a wrist run from its raised hand to the chest of everybody it drags**, both ends go along, and the player and their minions are drawn leaning after them, chest first; when the drag ends the threads snap and they stand up again. With no group on the floor it pulls to 1.5 metres in front of itself, and never past a group that is already close. Resistance to crowd control shortens the drag, and an immunity to it stops it.

**One pull at a time on a floor, and 4 seconds of rest after each.** An Angler that finds a pull under way shoots. So does one whose drag a wall would stop, and one whose player already stands within 2.3 metres of the group's middle, or with no group within 2.3 metres of the place in front of itself, because nobody could walk out of that circle in time.

### **The Gorge**

**The Gorge is the Void's heavy fighter, one alone.** The project owner agreed to it on 2026-12-24. It is wide and low, on four thick limbs, and its whole back is a mouth. Its skin stops most of a blow: it has as much armour as the Abyssal Warden and 35% resistance. The Void's floors hold it since 2026-12-30 (`bTheGorgeIsPlaced`). Its figures come out of `sim/analyse_six_new_creatures.py`, to be moved by play.

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Bite | Heavy | Movement | `Mode=Charge; Range=5; Radius=0.8` | a 5 s cooldown | Yes: a lane for 1.3 s |
| Slap | Basic | Strike | `Radius=2; Angle=90; MaxTargets=1` | its 2.0 s attack interval | No |

#### **It is soft while its mouth is open**

It marks a lane 5 metres long and 1.6 metres wide towards the player and draws back. Then it throws itself down the lane in 0.35 seconds and bites whoever stands in it as it arrives, for 300% of its damage. After that its mouth stays open for 1.5 seconds and shuts in 0.4. Until it is shut it stands still, begins nothing and takes half as much damage again, from every side. It bites every 5 seconds. Stopped on its way, by a stun, a pin, fear, a wall or whatever holds it, it bites nobody and its mouth does not open.

Between bites one arm comes down on whoever stands in front of it, then the other, 0.6 seconds after it is raised. The arm reaches 1.25 metres from the edge of its body, which is 2 metres from its middle.

### **The Splinterer**

**The Splinterer is the Void's far shooter, one alone, and the only one whose shot does not come from it.** The project owner agreed to it on 2026-12-24. It is thin, upright and made of splinters round a tear in the air. A third of its health again is energy shield, and it wears no armour. The Void's floors hold it since 2026-12-30 (`bTheSplintererIsPlaced`).

| Ability | Slot | Shape | Parameters | Runs on | Telegraphed |
| :-- | :-: | :-: | :-- | :-: | :-: |
| Step Through | Movement | Movement | `Mode=Blink; Range=8` | a 10 s cooldown | No: the second tear shows where |
| Shard | Basic | Projectile | `Range=8; Radius=0.4; Speed=2400` | its 2.5 s attack interval | Yes: a lane for 1.0 s |

#### **Its shard comes from the side or from behind**

It must see the player within 14 metres. A second tear opens 3 metres from the player, on a side where the floor is free and never on the way to the Splinterer, and a lane 8 metres long and 0.8 metres wide is marked from there through the place where the player stands. A second later a shard flies down the lane and strikes everybody in it for 200% of its damage. Where the player is walled in on every other side, the tear opens between the two.

#### **Somebody near makes it leave**

When somebody is within 4 metres it does not wait for its next shot: it folds into its tear in half a second, is gone for half a second and unfolds in half a second out of a second tear 8 metres away, straight away from them where the floor allows. The second tear stands open while it is gone. While it folds and unfolds it stands still and can be struck, and stunned or pinned as it folds it stays where it is. While it is gone nothing strikes it; what already burns in it goes on. With less than 5 metres of free floor on every side it stays and shoots.

#### **Where the two stand**

No Demonic creature is left in a Void dungeon. One Gorge takes the two Brutes' group, one Splinterer the Corrupted Sentinel's, one of each together the Abyssal Warden's, and two groups of three Voidlings the ten Imps'. Those two stand in one room, 16 to 24 metres apart along the way between them, one nearer to the entrance than the other where the room allows, so that the player wakes one and then the other. Where a room has no second spot only one group stands there. A Horde wave, whose groups are half as large, has the pair as a pair and one whole group of three Voidlings.

# **XI. Cataclysm Quest Mechanics**

Each Cataclysm has a unique world mechanic that layers onto the standard dungeon defense gameplay. These mechanics define the strategic challenge of each run and must be addressed to unlock the Cataclysm boss dungeon.

  

## **Hell on Earth (Demonic)**

Infernal Rifts tear open across the map, spawning dungeons without needing a direct path. Players must assault Rifts, destroy the four altars powering each one, and seal 10 Rifts to challenge the enemy capital. Unchecked Rifts spawn a dungeon on an adjacent city every 5 days. Dying during a Rift assault triggers a Surge.

**The Rift, as the owner ruled it on 2026-11-24 (issue #51).** Each is the owner's chosen option, verbatim, with what
it means.

- **A Rift is the Demonic Quest dungeon**: "Rift = Quest dungeon (Recommended)". Sealing a Rift is clearing it, and
  one sealed Rift is one of Demonic's 10 quest objectives, as one cleared Quest dungeon is one objective. The Quest
  dungeon rules hold for it: it is Sacrificial (two modifiers a difficulty tier, and one boss, at the last floor's
  exit), it hits its city on its timer, and it moves when its city falls.
- **A Rift is four floors deep, with one altar on each floor.** The owner, later the same day: "Rift are quest
  dungeons yes, but we determined they have 4 pillars the player needs to destroy. So... let's make them 4 floors? Is
  that reasonable? Their difficulty would need to be increased a decent amount, but that seems fair to me." And:
  "Keep the short timer for rifts. It's only fair, it has 4 floors. If you keep on top of them it wont matter." Its
  timer is the ordinary depth-scaled Quest timer for four floors. **Its added difficulty is a Sacrificial dungeon's,
  double the modifiers**: 2 at difficulty tier 1, 8 at tier 4, 16 at tier 8. The owner, 2026-12-02 (issue #3028),
  verbatim: "I know we just changed demonic rifts to always have 8 modifiers, but I think instead they should just be
  sacrificial dungeons. Same effect, less overwhelming on low tiers." This replaced the rule that every Rift carries
  eight.
- **Where the altars stand**: "One per floor, spread (Recommended)": altar i on floor ceil(i x floors / 4), the spread
  ruled for a Fallen City's bosses on 2026-10-29; a Rift of fewer than four floors puts the rest on its last floor. At
  four floors that is one altar on each floor. The spread is kept for a Rift of any other depth -- one Demonic sent
  before Rifts were made four floors deep -- at most one a floor,
  the rest on the last.
- **An altar** "does not attack, has the floor boss's health, and seals its floor's stairs while it stands, as the
  Heavenly Core does". Its health is the floor boss's at Common, as the Core's is. "The Rift is sealed when the last
  altar falls and the boss is dead": the last floor's stairs, which clear the Rift, stay sealed while its altar or its
  boss stands. The floor panel names the Rift and says how many of its four altars have fallen and what seals the way
  on; each altar wears the word "Altar" under its health bar.
- **No chasm opens on a floor holding an altar, and a fall in a Rift lands no deeper than the next floor holding one**
  (Those in the Dark). A judgement by the session that built the altars, so a fall never carries the player past an
  altar; a four-floor Rift has no chasm at all.
- **Where a Rift opens and what it sends**: "Anywhere but the Pillar (Recommended)": on any standing city except the
  Pillar, behind the front included, weighted by the scheduler's tier weights (Outpost 5, Bulwark 3, Sanctuary 1.5).
  Every 5 days, counted from the day it opened and not reset when it moves, an unsealed Rift sends an ordinary Basic
  Demonic dungeon, made as a surge makes one for that city, to an adjacent city a surge could target; nothing is sent
  when no neighbour qualifies.
- **A death in a Rift**: "Every death, no gap (Recommended)": each death during a Rift assault brings an ordinary
  surge at once, with no least-interval brake. Since 2026-12-23 it also resolves the Rift, as a death resolves every
  Quest dungeon: its city is hit, its timer is full again, it may move, and its altars stand again on the next walk.

What is written for the game and not yet built or run: the four altars, their seals and the boss's, the panel line
and the saved state (issue #51 slice B1); and the Rift on the empire map in the paragraph below, its four-floor
depth, its modifiers, where it opens, the 5-day spawn, the surge on a death and the map's marks (slice B2).
The two are built and run together in one window.

**The Rift on the empire map, as the owner ruled it on 2026-11-24 (issue #51).** A Rift is a Demonic Quest dungeon ("Rift = Quest dungeon (Recommended)"), so sealing one is clearing it, one of Demonic's 10 objectives. It opens on any standing city except the Pillar, cities behind the front included, by the tier weights a surge uses ("Anywhere but the Pillar (Recommended)"). It is exactly four floors, one altar on each ("let's make them 4 floors?"), with the ordinary Quest timer for four floors ("Keep the short timer for rifts. It's only fair, it has 4 floors. If you keep on top of them it wont matter."). It is a Sacrificial dungeon and carries double the modifiers, two a difficulty tier (the owner, 2026-12-02, issue #3028; until then it always carried eight), and they are the whole of its added difficulty: its floors are an ordinary four-floor dungeon's. A Rift saved before that change is Elite with eight modifiers and stays so until it is sealed. At difficulty tier 1 a Rift never draws the Demonic Guide; at tier 2 and above it may, as any modifier is drawn. The owner, 2026-11-25: "Make demonic guide not spawn on the Rifts. It would be really annoying if you're trying to destroy a pillar and you can't because that guy will kill you if you let him get out of range.", and a moment later, "at least not on t1" (a pillar is a Rift's altar). Every 5 days from the day it opened, not reset when it moves, an unsealed Rift sends an ordinary Basic Demonic dungeon, made as a surge makes one for that city, to an adjacent city a surge could target, and nothing when no neighbour qualifies; there is no limit on how many of its dungeons stand ("No limit"). Each death in a Rift brings an ordinary surge at once, with no least-interval brake ("Every death, no gap (Recommended)"). The capital map marks a city holding a Rift and gives each Rift's days until it next sends. Measured in the simulation before the game was written, with eight modifiers and not again since: at difficulty tier 1 with no empire tree a 4-floor Rift with no limit loses about 15 cities of 24 against 10.4 without Rifts, at about the same win rate (42% against 44%); the figures are in `docs/DECISIONS.md`, 2026-11-24. The drop rarity fix (issue #2853) cannot move them, since those campaigns do not model gear drops, so they stand as measured, as play-test points (the coordinating session's ruling of 2026-11-25).

  

### **The bosses of the last floors (ruled 2026-12-23)**

**Each Cataclysm has its own boss at the end of its ordinary dungeons.** The project owner approved the five fights below and War's siege dungeon on 2026-12-23, verbatim: "Yes, all six". Until then the Gatekeeper stood there for every Cataclysm but War. Each boss is built when its creature exists; until then the Gatekeeper keeps its place. A Cataclysm's own arena boss (the Psyker, the Gatekeeper of the graveyard, the Warlord, the Void Nexus) is not one of these.

**True for all of them.** About one minute for a fight was the aim; on the row below it is longer, and the same for every boss of a floor: with the simulation's reference character 112 seconds at tier 1, 283 at tier 4 and 431 at tier 8, hitting without a pause. They fight in any boss room; only the Siege Commander has a battlefield of his own. A phase change lasts 2 seconds, in which the boss takes 90% less damage. Damage is given as a share of the boss's ordinary hit, and every warning is a red marking on the floor. At the Boss rung their health, damage and armor are built from the Gatekeeper's row, health 5.0, damage 2.1 and armor 2.5, and not from the ordinary creature's. **That one row is the strength of every floor's boss**: whoever changes it for the Gatekeeper changes the Abyssal Warden and the Champion as bosses, and the arena bosses that read it, as well.

**The Abyssal Warden: every boss floor of a Demonic dungeon, a Rift's last floor among them.** The floor remembers where it has been. Its charge and its line leave cracks, which hurt nobody until it roars; then every crack breaks open together with the ring around it.

| Attack | Warning and numbers |
| :-- | :-- |
| Sunder | None; reaches 0.9 metres, every 2.4 seconds, 100% |
| Stampede | A lane 12 metres long and 3 wide, 0.83 seconds, every 5 seconds, 100%. Leaves a crack where it stops |
| Split the Floor | A lane 12 metres long and 2 wide, 1 second, every 8 seconds, 200%. Leaves a crack at its end |
| Molten Roar | A ring of 6.5 metres and 3 metres round every crack, 2 seconds, every 12 seconds, 400%. Whoever stands in two of them is hit once |

- **At most four cracks are open; a fifth closes the oldest.** The roar closes the cracks it broke open. A crack never lies inside a wall: a charge or a line that meets one leaves its crack where it stopped.
- **A way out of every roar is always left.** A crack that would close the last way out within the walk the warning allows is not broken open by that roar and stays. Where the ring alone would leave no way out, as with the player in a corner of the room, it does not roar.
- **At half health it changes phase.** From then on it charges three times in a row, each time at the player anew, and roars right after the third. After a row it begins no new one for 6 seconds: in that time it splits the floor and strikes with its fists, and that is the player's time to strike.

**The Lich: ordinary Death dungeons.** The player decides by where they stand who comes back. As a boss he cannot be interrupted; instead each body he wants gets a pale sign on the floor, and one whose sign the player stands on stays dead. Built after the Unburied exist.

| Attack | Warning and numbers |
| :-- | :-- |
| Grave Bolt | None; 8 metres, one a second, 100%. Every fourth time a fan of five |
| Grave Burst | A circle of 3 metres round him, 1.3 seconds, every 8 seconds, 250% |
| Raise the Fallen | Pale signs for 2.5 seconds, every 10 seconds, on up to three of the last dead within 10 metres. The signs hurt nobody, and what he raises is worth nothing |
| Wall of Bones | A strip 8 metres long and 1.5 wide, 1.2 seconds, every 15 seconds, 150%. It stands for 6 seconds, stops his bolts as well as the player, and breaks after three hits. The first to go if it is a nuisance in narrow rooms |

Four Unburied come with him, and four more at the phase change. **At 40% health** he falls to dust and three jars stand round that place; a light jumps from jar to jar once a second for 6 seconds, and hits on the jar that holds it count as hits on him. Then he stands up again and raises five instead of three.

**The Cursed Abomination: Death's Quest dungeon.** A creature of its own, many corpses sewn together, 5.4 metres tall, and not a stronger Lich. One rusted city bell hangs from it for each fallen city, ten at most, and its body is 5% larger for each city and for each Abomination killed before it, 25% at most; what a blow finds of it stays as wide. It eats its own horde, and the player fights the horde to keep it from healing. It walks 2.5 metres a second. In its full form it is Death's last boss ("Who the bosses are").

| Attack | Warning and numbers |
| :-- | :-- |
| Sweep | A half circle of 4 metres, 1.5 seconds, 200%, from the right and from the left in turn. One lands every 3 seconds while the player is in reach |
| Fall | A circle of 5.5 metres, 2 seconds, every 14 seconds, 400%. It lies for 0.6 seconds and needs 1 more to get up, 1.8 once it walks upright: the player's time to strike |
| Feed | Every 20 seconds of fighting, counted from the start of one to the start of the next, the three nearest dead within 15 metres run to it, and pale threads show which, for 5 seconds. Each that arrives is eaten and gives back 2% of its health; it pays nothing. One killed, stunned or bound on its way gives nothing. Its chest stands open and it does nothing else meanwhile. With nobody near it does not begin. Bosses, things and the player's own minions are never taken |
| Throw | Second phase only: one of its own dead, within 14 metres, who then gets up and fights and is worth nothing; at most six of them are alive. A circle of 2.5 metres, 1.1 seconds, every 8 seconds, 150% |

**At half health** it rises, in 2 seconds in which it takes 90% less, and walks upright; from then on it throws, and Feed takes five. A rise that falls due during an attack comes right after it, and the 90% less comes with it and not before. Loaded below half its health it stands upright already. It comes up out of a still heap of corpses with its wave, in 2 seconds.

**The Watcher: ordinary Void dungeons.** A heavy black crawler on two huge front arms, with three violet eyes side by side in one wide mouth of teeth. The player stands where it does not look. It turns only 50 degrees a second, so somebody close to it can run round it faster than it turns.

| Attack | Warning and numbers |
| :-- | :-- |
| Stamp | A circle of 3 metres where the player stands, 1.26 seconds, its ordinary attack, 100%. It strikes with an arm ahead, to the left or to the right, or kicks behind it, whichever is nearest, and its body turns until that limb comes down on the circle |
| Stare | A wedge of 45 degrees from its eye, ending 12 metres from its middle, 1.5 seconds, every 6 seconds at most, 150%. It begins one only at somebody an eye of its already sees |
| Snap | A circle of 5 metres round itself, 1.5 seconds, every 10 seconds, when the player is that near, 200% |
| Dropped Eye | Every 12 seconds, between two attacks, it spits one of the mouth's eyes to 4.5 metres from its middle, two at most; that takes 0.95 seconds, and its place in the mouth stays empty while the eye lies. Each lies for 15 seconds and burns a lane 12 metres long and 1.2 wide toward the player every 4 seconds, after 1.2 seconds, 50%. It has 2% of the boss's health, can be killed and pays nothing. It is a thing and not a creature: no rule binds, sacrifices or raises it |

- **At half health an eye opens on the back of each shoulder**, so it looks three ways, a third of a circle apart, and each wedge begins at its own eye. All three wedges warn and strike at the same moment; the player stands in one of the gaps between them. From then on 2 seconds pass between its attacks instead of 3.
- **Its eyes die with it.** The fight is seen from 12 metres.
- **In a Hollow it sleeps** until the last seal is shut.

**The Champion: ordinary War dungeons.** He keeps the Centurion's greatsword, throw and return, and his guard. His swords in the ground say where he will be next.

- **Broad Cut:** a half circle of 4 metres, 1.5 seconds, every 8 seconds, 200%. It pushes the player 4 metres away.
- **At half health he draws a second sword** and throws both, one after the other. When both stand in the ground he runs from the first to the second and cuts everything between them: a lane 3 metres wide, 1.2 seconds, 250%. Then he has both back.

**The Siege Commander: War's Quest dungeon** (its floors are under World War below). He gives orders the player can read before they are carried out, and he is weak alone. He wears the Gunner's body in rusty iron and a skull mask, with a long black coat. His battlefield is an open field of about 50 by 36 metres, divided lengthwise by two rows of flags into three strips of 12 metres. Its rules are built since 2027-01-01 and nobody has played it; his own body and the effects of his orders come after them.

| Order or attack | Warning and numbers |
| :-- | :-- |
| Signal Shot | Four circles of 3 metres, 5 metres apart, from where the player stands onward in a line away from him; the first after 1.3 seconds, then one every 0.7; every 12 seconds, 200% each. None is fired past the edge of the field |
| Forward | A line of eight shields comes out at the far end, by him, and walks down one strip; the strip before it is marked, 12 metres wide, 1.5 seconds; every 20 seconds, 150% once and a push of 4 metres, at most one a second. They walk 3 metres a second, and where one is dead the player walks through. It takes the strip the player stands in. A shield that cannot push whoever stands before it stops there and is an ordinary soldier; the others walk on. 2.5 metres before the near end, where the player came in, they come apart and are ordinary soldiers, worth nothing |
| Pistol | A lane of 14 metres wherever the player stands in it, 1 second, every 4 seconds, 100% |
| Step Back | A circle of 3 metres, 1.3 seconds, every 10 seconds, 100% and a push; he walks behind his nearest squad |

Two squads stand at the start. Every 40 seconds he calls one more, never more than two at once, and called squads are worth nothing. **At half health** he fires on his own field: every 25 seconds the great weapon strikes all three strips in an order shown by one, two and three black flags, the first after 4 seconds and the others 2 seconds apart, 600%. It kills his own soldiers too, for nothing, and not himself.

His orders follow six rules more:

- He orders only against the player, and never against a minion. With no player in reach he does nothing.
- One order begins at a time, and one second passes before the next.
- No new line walks before the fight is 6 seconds old or while more than three soldiers of the last line are alive.
- The line and the great weapon never come at the same time, in either order: each waits for the other to be over.
- A called squad is the kind that is missing, shields or shooters. Called soldiers alive at once, squads and line together, are never more than 24.
- The three strips are never struck in the same order twice running.

When he dies every order on its way ends, his shot in the air too. His soldiers stay and can be fought.

Nothing of a dungeon modifier stands on his field. A modifier that places things (relics, altars, totems, portals, control points and the like) is not on this floor and is not counted there; the dungeon's other floors keep it. The wagon of Supply Lines is not struck by his line or his great weapon.

### **The Psyker, the Demonic Cataclysm's boss (ruled 2026-12-04; its ground fight, air phase, finale and breakable pillars are built, #3037 P1, P2, P3 and P4)**

**The Psyker replaces the Gatekeeper as the Demonic Cataclysm's boss, in the Demonic arena of the Cataclysm dungeon
only.** The project owner, 2026-12-04, verbatim: "I have that "Psyker" enemy that I think we should use for the
demonic cataclysm boss. I think it has a bunch of attack animations and stuff too we can build around to make a real
boss fight", and: "I want it to feel like a real boss fight. Not just a damage sponge where you just go dps it down
and it dies. It should be challenging, have phases/abilities/etc, mechanics you have to play around". The Gatekeeper
stays as the ordinary dungeons' floor boss and as the stand-in for Death's and War's bosses (since 2026-12-23 each
Cataclysm gets a floor boss of its own: "The bosses of the last floors" above). The full fight, its
sources and every figure's reasoning are in `docs/Proposal_Psyker_Boss_Fight.md`; Path of Exile 2's endgame bosses
were read for principles only, by the owner's "Inspiration is fine, copying is not".

**Its length comes from when damage can land, not only from how much health it has.**

| Phase | Health | How it fights |
| :-- | :-- | :-- |
| 1, Grounded | 100% to 65% | On foot. Three Soul Anchors stand at the room's edge, tied to it by visible tethers, and make it harder to hurt while they stand |
| 2, Ascended | 65% to 30% | In the air over the room, held up by Psychic Conduits. This phase ends when the last conduit breaks, not on health |
| 3, Unbound | 30% to 0% | On the ground again with every phase 1 attack; at 20% it splits into three bodies; its finale, Psychic Collapse, follows the split |

| Attack or mechanic | Phase | What the player must do |
| :-- | :-- | :-- |
| Mind Lash: a 120° cone, 3 m out | 1, 3 | Step out of the cone |
| Hurled Ruin: a block of floor thrown as a projectile that stops on geometry, bursting 4.7 m where its circle is drawn | 1, 3 | Put a pillar between themselves and the Psyker, or walk out of the circle; each pillar breaks after three blocks |
| Psychic Echo: the path the player walked in the last 3 seconds erupts | 1, 3 | Leave the glowing path and do not walk back along it |
| Soul Anchors, each holding 30% of its maximum health | 1 | Break the anchors |
| Ascension and Psychic Conduits, each holding 30% of its maximum health | 2 | Break the conduits |
| Dive: a flight along a line 9.4 m wide, to the room's wall, passing over the stone pillars | 2 | Step off the line, or use a Movement skill |
| Mind Rain: three circles of 4.7 m, one every 0.7 s, each where the player stands as it is placed | 2 | Keep moving |
| The Fall: the last conduit breaks and it lands, taking 50% more damage for 6 seconds | end of 2 | Be near it and spend everything |
| Mirror Split | 3 | Kill as many of its three bodies as possible before they join |
| Psychic Collapse: cast from the room's middle as the bodies join and every 20 seconds after, sheltered from as Psychic Nova is; 22 m whatever the bodies killed, and by the bodies killed at 2600%, 1740% or 860% of a hit, warned for 3.1 s, 4.6 s or 9.3 s | 3 | Get behind a pillar |
| Psychic Nova: every 20 seconds it jumps to the room's middle and, after a 2.0 s channel, strikes everything in the room at 1200% of a hit, except what a wall or a stone pillar shelters from the middle, traced as a projectile's line is | 1, 2, 3 | Get behind a pillar; only the ground it can reach is marked |
| Psychic Bolt: a quick cast at a target beyond 3 m, at 60% of a hit, starting 1 m above the floor and flying on past where its target stood to 44 m, the round room's width, unless something stops it first | 1, 3 | Step aside from it, or take it |
| Psychic Pressure: an aura striking everything within 6 m of it once a second, at 40% of a hit, its reach drawn as a ring on the floor that follows it | 1, 2, 3 | Stand off, or recover the health |
| Pillar shots: each anchor and conduit standing fires a shot at where the nearest player stands once every 6 seconds, at 30% of a hit, from anywhere in the room, flying on past where the player stood to 44 m, the round room's width, unless the player, a wall or a stone pillar stops it first | 1, 2, 3 | Step aside from the shots, or break the pillars |

- **Its steady damage applies none of its on-hit modifiers.** Psychic Pressure is a hit, met by the player's
  defences, but it adds no Infernal Brand stack and applies no Withering Blows, Touch of Nothing, Mortal
  Reminder or Haunt, as a damage over time tick applies none (issue #2874). Ruled by the coordinating session on
  2026-12-05, after the owner died to five Infernal Brand explosions whose stacks were beams. The pillar shots
  that replaced the beams applied none either until the owner's sixth play, and apply them since (below).
- **Its pillars fire shots, and its aura's reach is drawn, 2026-12-05.** After a second loss the project owner said,
  verbatim: "Ok, the issue is the beams from the pillars are instant, undodgeable, an have no projectile you can even see." So each anchor and conduit
  standing fires a shot, flat, toward where the nearest player stood when it fired: a player who steps aside takes
  nothing. Until the owner's sixth play a shot came every 2 seconds at 10% of a hit, what a beam gave a player who
  never moved, and applied none of its on-hit modifiers; the pace bullet below has what changed. Psychic
  Pressure's 6 m reach is drawn as a ring on the floor that follows it. Ruled by the coordinating session under
  the owner's delegation; `docs/DECISIONS.md` has the reasons.

- **It attacks the player, not the player's minions, 2026-12-05.** In that second fight 17 of its 18 attacks were
  begun on the player's Bolt Turrets, the nearest things it could attack. The project owner ruled, verbatim:
  "it should target you unless a minion/gadget/trap has a taunt effect or something that pulls aggro", and of which creatures, "Just the cataclysm bosses". So every Cataclysm boss dungeon's arena boss, and
  each body the Psyker splits into, takes the nearest player at any distance in its room, below a taunt and above
  every other choice. A boss stays immune to taunts (the owner, verbatim: "yeah leave them immune to taunts"), so in
  play it always takes the player. Its areas still strike
  minions inside them. Ordinary creatures and ordinary dungeons' bosses keep taking the nearest hostile thing.

- **Psychic Nova, 2026-12-05.** After the owner's third play, which they won in 83 seconds with none of its attacks
  reaching their health, every 20 seconds (25 until the owner's sixth play) it jumps to the room's middle (2.042 seconds), channels for 2.0 seconds
  and strikes everything in the room at 1200% of a hit (400% until later that day). **It behaves as a projectile
  does**: what a wall or a stone
  pillar stands in front of, seen from the room's middle, is spared, because the line from the middle is traced
  against the room's geometry on the channel a projectile's flight stops on, and everything that is not the room's
  own static geometry is passed through: every creature, and a dropped item, a ground zone, a deployed trap or
  gadget, a telegraph marker and a projectile. A creature's body does not meet that channel at all, and the trace
  passes one that would.
  So its own Soul Anchors and Psychic Conduits never block it, nor does a player's turret. The project owner,
  2026-12-05, verbatim: "The easiest way to do the cover part is by making those big attacks behave like projectiles
  I think. That way they can hit walls and such but wont just go around them." and "The bosses soul anchors and
  conduits shouldn't be blocking its own attacks by the way". A pillar broken during the channel shelters nothing,
  and each Nova a stone pillar shelters the player from takes one of its three blocks, once however many it
  shelters; the owner: "Yes to the nova taking a pillars hits". **Only the ground it can reach is marked**, for the
  whole warning: the marking is drawn from 720 rays out of the room's middle, each the same trace and each stopped
  where it is blocked, so the floor behind a pillar is left unmarked, and is marked again when the pillar breaks.
  The owner: "when telegraphing those big attacks they need to not cover places where they can't hit. So if you're
  hiding behind a pillar and the nova starts charging, you should be able to tell where the safe spaces are."
  **It and Psychic Collapse are the markers larger than the cap for the body it stands in**, because they are
  escaped by cover and not by walking. The worst-placed player is 13.5
  metres from shelter, 3.4 seconds at the default speed and 2.3 at 5.92 m/s, since the stone pillars were halved to
  2 metres across on 2026-12-06 (11.2 metres, 2.8 and 1.9 seconds before). Only in its round room; never while it is split. Ruled
  by the coordinating session under the owner's delegation; `docs/DECISIONS.md` has the reasons and the research.

- **Its flight stays low and inside its room, 2026-12-05.** The project owner, verbatim: "When he hit his flying
  stage he started flying over the wall and just kinda hung out there till I knocked him out of the sky." and "yeah
  he's just flying way too high. You can only see his shadow". Its body rises 1.5 metres in the world while it
  flies, whatever its size. It rose 3 metres of its own unscaled space, which at the Cataclysm Boss rung's size is
  7.46 metres, and seen from the camera's 60 degrees a body that high is drawn about 4.3 metres beyond where it
  stands (7.46 / tan 60°). Dive's line stops its body, at its size, inside the
  wall, and while it flies its body is kept inside the wall. The height is ruled by the coordinating session, so
  that the feet and the lower body stay in view: a body 7.1 metres tall at that size cannot be wholly on screen at
  the camera's pitch.

- **Its Dive passes over the room's stone pillars, 2026-12-06.** The project owner, asked after a dive stopped on a
  pillar: "Flies over pillars (Recommended)": the dive passes over the pillars to the end of its line; the pillars
  still shelter the player from the finale and still block the player. Its body runs to the end of the line its
  wind-up drew, and the room's wall still ends it.

- **It is never fully immune**, and while it is in the air its health stops at 31% until the conduits break. The
  project owner chose this on 2026-12-04 ("Keep ban + 31% floor"), keeping the rule that no boss has a window in
  which it cannot be hurt.

- **Its reductions multiply and never add**, by the rule in "Damage Taken" that each "more" or "less" damage taken
  is a separate multiplier. The anchors are one multiplier of 75% times the share of anchors still standing, however
  many there are; the conduits are one of 50% while any stands. The most it is ever reduced is 0.25 × 0.5, 87.5%.

- **Mirror Split, to the owner's shape.** The project owner, 2026-12-04, verbatim: "Things that die in 1 hit are
  basically irrelevant, especially in a boss fight. Maybe they should be clones and each one gets 33% of the
  remaining health, and killing them lowers the power of the finale?" At 20% the Psyker becomes three bodies, each
  holding a third of its remaining health, and they jump to three points spread across the arena, so the player
  chooses which to chase (the owner chose "Spread across arena"). After 20 seconds the bodies still standing join
  again with their remaining health added together (the owner chose "Rejoin after 20 s"); since the owner's sixth
  play each body holds 2.5 times its third and the sum is divided by 2.5 (below). Killing all three kills
  the Psyker, and the finale is skipped (the owner chose "Psyker dies, no finale").

- **Its bodies attack from where they stand, and its finale shrinks with each kill, 2026-12-05.** The project
  owner, verbatim: "When he splits into his mirrors they just mostly stand around for a long time doing nothing?
  Youd expect them to launch their big fireball attacks and try to kill you from range but they mostly do nothing.
  The finale is a pretty small circle"; and "For the finale, it should be bigger if all 3 of the mirrors remain
  alive, and shrink by 33% per one killed. Probably can do the same sort of thing for the damage and cast speed of
  it too". So each body casts Psychic Bolt from across the room, two seconds apart, and throws Hurled Ruin on a
  timer of its own, every 6 seconds, the three throwing as they land, 0.3 seconds apart (until the owner's sixth play,
  every 8 seconds, first 1, 3.5 or 6 seconds after landing). Psychic Collapse's radius is 22 m whatever number
  of its bodies are killed, so it always reaches the round room's wall and only cover escapes it: the owner,
  2026-12-06, "For the finale attack, I think we should keep it at it's full size regardless of how many of them you kill. Killing the mirrors only lowers damage and cast speed." With none, one and two of its bodies killed it strikes at 2600%, 1740% and 860% of a
  hit, warned for 3.1, 4.6 and 9.3 seconds, the same at every rung. Until 2026-12-06 its radius shrank too, to
  14.7 m with one killed and 7.3 m with two. It is cast from the room's middle and spares what a wall or a stone
  pillar stands in front of, as Psychic Nova does, and unlike the Nova it takes no block from the pillar. Its
  largest blows struck a third as hard until then: Hurled Ruin and each Mind Rain circle 450% of a hit, Dive 600%.
  Ruled by the coordinating session; `docs/DECISIONS.md` has the reasons.

- **Its pace, after the owner's sixth play, 2026-12-05.** It won again, and the log showed the Psyker 33 seconds
  in the air with two attacks: Dive and Mind Rain reached 14 metres, the player stood 18 to 20 metres out, and
  the flying Psyker never walks. The project owner, verbatim: "I'm not sure what it is, maybe its abilities need shorter cooldowns or something to make it interesting. I think we can assume a player at the end of t1 will have a higher movespeed like I do."
  So from the air Dive and Mind Rain reach the whole room; it attacks every 1.5 seconds, an interval of its own
  (the Gatekeeper's stays 3 seconds); Hurled Ruin is cast every 6 seconds, Psychic Echo every 8, Mind Rain every
  4 and Dive every 8, and Psychic Nova comes every 20 seconds. Psychic Bolt is last in its order, so it is cast
  only when nothing before it is ready. Its brain says in the log which ability it chose and which were ready,
  cooling down or out of range. Its smaller attacks strike harder. The project owner, verbatim: "the smaller attacks should probably do more damage. Like the fireballs from the pillars, you just don't need to dodge them at all"; and "The pillars' fireballs can probably contribute to infernal brand stacks now since they're projectiles you can see and dodge". So Mind Lash is 150% of a hit (100% until then), Psychic Echo 250%
  (150%), Psychic Bolt 60% (30%) and Psychic Pressure 40% a second (10%), still applying no on-hit modifiers. Each
  anchor and conduit standing fires every 6 seconds at 30% of a hit (every 2 at 10%), all at once, and a shot that
  lands applies its on-hit modifiers, Infernal Brand among them, because it can be seen and stepped aside from.
  No cap on a volley was set: six pillars stand only when the player left all three anchors standing into the
  rise, keeping their 75% reduction, and an explosion about every 5 seconds from shots that can be dodged is the
  price of that. Each split body holds 2.5 times its third of the Psyker's health, because in that fight the bodies
  were struck from the split onward, through the 3.25 second dodge and jump, and died before they acted. The
  Psyker's own health while it is split and when the bodies join is what they have left divided by 2.5, so the
  split adds no health and takes none away, and damage dealt to a body counts 1/2.5 of itself toward it. Ruled
  by the coordinating session; `docs/DECISIONS.md` has the reasons.

- **Its shots fly on past where they were aimed, after the owner's seventh play, 2026-12-06.** The project
  owner, verbatim: "It's good enough for now. I think we need to increase the range of the pillar fireballs but other than that the telegraphs went much faster and it felt like if I wasn't always moving I would have gotten hit a lot more."
  Until then a pillar shot and a Psychic Bolt stopped at the point they were aimed at, where the player stood
  when they were fired, so a player who kept moving had always left that point: in the seventh fight's log none
  of about 29 pillar shots and none of 21 Psychic Bolts struck the player. Both are still aimed at where the
  player stood, and now fly on along that line to 44 metres, twice the round room's wall radius, unless the
  player, a wall or a stone pillar stops them first. A step across the line still dodges one; a step back along
  it does not, because a shot flies at 10 metres a second and a bolt at 14, against the 5.92 assumed for the
  player. A shot a stone pillar stops is not one of the pillar's three blocks. Ruled by the coordinating
  session; `docs/DECISIONS.md` has the reasons.

- **Every telegraph is escaped by walking** under the wind-up rule in "How long a wind-up lasts", **except where
  a Cataclysm's boss is allowed more** ("The wind-up has a ceiling", 2026-12-05): Hurled Ruin, Dive and Mind Rain
  are warned for less than their size asks. No marker is larger than the cap for the body it stands in, 6.72 metres
  unscaled and 7.76 metres at the Cataclysm Boss rung, except the markings of Psychic Nova and Psychic Collapse,
  which are escaped by cover (above). Until 2026-12-05 this said "its 6.5 metre cap", which is
  the standard 0.48 metre body's cap and smaller than the Psyker's.

- **Its health, its pillars and its steady damage, 2026-12-05.** After playing the fight the project owner said,
  verbatim: "I did the boss fight, and it was extremely easy. That guy needs a lot more health"; "the things that spawn that you have to destroy need a lot more health as well. They died in seconds"; and "Also, make sure that boss actually does damage. Not everything needs to be some slow wind up ability the player can dodge, it's ok if they get hit by stuff. This is a gear check as well as a boss fight". So it held five
  times its rung's health from that day, and it now holds its tier's multiple, as every arena's boss does ("The arenas"); each anchor and conduit holds
  30% of its maximum health; and three sources of damage land without a long warning, Psychic Bolt, Psychic
  Pressure and the pillar beams, which became dodgeable shots the same day (above). Their percentages are provisional until a play of the fight measures the boss's
  real hit. Ruled by the coordinating session under the owner's delegation; `docs/DECISIONS.md` has the reasons.

- **The Psyker's art is the `PsykerEpic` pack**, which exists only in the main checkout. Which of its attack clips
  plays which attack was chosen from the strike times an editor run recorded on 2026-12-04 (Mind Lash on Attack6 at
  0.518 s, Hurled Ruin on Attack1 at 0.672 s, Psychic Echo's cast on Attack4; every clip's figures are in
  `game/docs/enemy-source-assets.md`, "The Psyker"), and is provisional until the owner has seen it play. Tests that need its mesh
  check the mechanics with a stand-in body and report the art half as skipped.

- The thresholds, the counts of anchors and conduits, the reductions and the timings are proposals for tuning after
  play, except where the owner's choice is quoted above.

## **Dead Rising (Death)**

Cursed Abominations spawn as cities fall, growing stronger with each subsequent loss. Players must defeat Abominations in their quest dungeon lairs to collect 5 Seeds of Undeath and unlock the enemy capital. Each fallen city adds a more powerful Abomination.

**Each Cursed Abomination the player kills makes every later one in that run 10% stronger**, in health, damage and gear drops alike, on top of the 10% for each city that had fallen when its lair appeared. It is counted when a lair is entered, so a lair that stands on the map already grows too, and the empire map and the city screen say the strength and why. The project owner, 2026-12-24, verbatim: "By the way, the death boss is that abomination thing, and it should also be the boss that comes out during the death horde quest dungeons. Kinda feeds into the idea that for each one you kill the next gets stronger." The 10% is the coordinating session's number, for tuning after play.

  

## **World War (War)**

Player cities become aggressive and begin attacking each other. Conquered cities immediately become Dungeon Cities. Quest dungeons spawn from major battles. Players collect 10 Essences of War from quest dungeons to unlock the enemy capital. A War quest's dungeon is always a Siege: it bites its city every day and moves on when the city falls, until the player clears it. At most two of them are made on one day, by waves and by falls together, each does a quarter of an ordinary Siege's daily damage, and its growth counts only the days it has stood on the city it stands on now; the owner, 2026-10-17, verbatim: "the first option, but make it up to 2 a wave. So they player isn't just stuck there forever waiting for the next surge to progress." The one Quest dungeon every Surge brings comes past those two as well, so a War Surge on a day that already has two brings one. One drawn onto a city that already holds a Siege goes to a city that holds none. **A city's fall to War starts the next one**: when the hit that felled a city was sent by War, a War quest Siege is made on a neighbouring city that holds no Siege, inside the day's two. This is the reading of "Player cities become aggressive and begin attacking each other" the owner accepted on 2026-11-24 ("Your recommendations work for all of those death/war questions"), with the details ruled by the coordinating session on 2026-11-25. Written for the game and not yet built or run (issue #51 slice B4); the rest of War is not built.

**A War Quest dungeon has eight floors (ruled 2026-12-23, written for the game on 2027-01-01).** Every floor is War's battlefield. City upgrades and the empire tree neither add floors to it nor take any away. The project owner approved it with the bosses of the last floors, "Yes, all six":

| Floors | What the player does |
| :-- | :-- |
| 1 to 3, the army | Every squad is Elite or higher, and there are no more squads than usual. The stairs open when 80% of those who stood there at the start are dead; who is called, raised or summoned later counts neither way. Those left fight on. Morale Break is never drawn for a siege: its soldiers flee, and only the dead open the stairs |
| 4 to 7, the siege weapons | Four weapons on each floor, marked on the floor map from the start. They are bombards, catapults and trebuchets, one of the three twice. A trebuchet stands only in a pit that lies at least 6 m off the way, and where none is free a bombard stands in its place. A squad guards each pit, but not one too near the entrance. They fire at the player in turn, one at a time, with a marked circle first, and none at a player in its own pit. The stairs open when all four are destroyed |
| 8, the battlefield | The Siege Commander, on a field of his own: see "The Siege Commander" below |

Each of floors 1 to 7 drops one item as it is finished, one rarity below the best of the tier. **A death ends the whole dungeon and nothing of it is kept**, as in every dungeon (the owner, 2026-12-23); this line said until 2027-01-01 that a finished part stays finished. Three army floors rather than two or five is to be looked at again once the first battlefield has been played. **Its timer is that of any dungeon of eight floors**, ten days and 1.6 for each floor, so about 23 days before the empire tree's days; a Rift's follows its four floors in the same way. In the simulation, against War alone, a siege's timer ran out on its city 12 times in a campaign of 21 sieges when it had 20 floors or more. With eight floors and this timer it does so twice in 12 sieges, and with a timer as long as before almost never, so the siege would threaten nobody. **Eight floors raise the campaigns won against War alone at tier 1 from 9% to 63%, where the other three Cataclysms lie between 53% and 63%** (150 campaigns each, measured on 2027-01-01; the figures of 2026-12-23 were 13%, 46% and 36% to 54%). At tier 4 War is won 61% of the time and the others 58% to 65%, at tier 8 63% and 63% to 73%. That is the simulation and not play, and it knows nothing of the battlefield: if that is harder than an ordinary floor, War is harder than these figures say.

The owner, 2026-10-16, verbatim: "The only quest dungeons that will be sieges are Wars. So this should be fine and provide the player with a bit of an incentive to address them asap." And, the same day: "Oh I should be more clear. War quest dungeons WILL be sieges. Each cataclysm's quest dungeons will be one specific type."

  

## **Pestilence**

A spreading plague infects cities via expanding Plague Zones. Each city has a Contamination Meter that drains population daily. Fallen cities become plague zones and spread infection. Players must defeat 5 quest dungeons to progress toward a vaccine and stem the tide.

  

## **Famine**

Essential resources become scarce. A rationing system distributes limited supplies. Dungeons drop 25% fewer resources per active quest dungeon. Players must defeat 5 quest dungeons to unlock the enemy capital.

  

## **Heaven's Wrath (Celestial)**

Celestial gates open and angelic armies pour through, imposing Divine Edicts as global penalties. Gates reduce healing, empower enemies, and cause random smite attacks. Players must seal 10 gates by destroying their Heavenly Cores. Edicts are 50% stronger inside gate dungeons.

**Divine Edicts.** A Divine Edict is a divine decree: it forbids one thing the player does, or makes the player pay
for doing it. Each Edict is a Celestial dungeon modifier, and it can appear in any Celestial dungeon as an ordinary
modifier. The owner, 2026-10-19 to 2026-10-21, verbatim: "Edicts are part of the Celestial cataclysm already. I think they just need to be written but the design document should have some examples. They're basically divine decrees that prevent/punish the player from performing certain actions." Asked whether the Edicts are ordinary Celestial
modifiers: "Yes, any Celestial dungeon". Asked about the eight below: "All eight". Asked whose the numbers are:
"Delegated, as proposed", so **every number in this table is under the owner's delegation**.

| Edict | The player action | Forbids or punishes | Base effect |
| :-- | :-- | :-- | :-- |
| Edict of Silence | using a skill | forbids | every 90 seconds, for 15 seconds, no skill can be used; basic attacks still work |
| Edict of Temperance | healing | forbids part of it | healing the player receives is halved, and life leech does nothing |
| Edict of Patience | a skill's cooldown | punishes | every cooldown takes 50% longer |
| Edict of Abstinence | spending mana | punishes | a quarter of a skill's mana cost is also taken from health |
| Edict of Stillness | a movement skill (a dash, leap or teleport) | punishes | using one slows the player by 40% for 3 seconds |
| Edict of Vigil | standing still | punishes | standing still for 3 seconds calls a smite on that spot for 10% of the player's maximum health, with the usual telegraph |
| Edict of Humility | landing a critical strike | forbids part of it | a critical strike deals no extra damage |
| Edict of Tithe | going down the stairs | punishes | taking the stairs down costs a tithe |

- **Two are already in the game as modifiers.** Edict of Silence is the existing modifier of that name, unchanged.
  Edict of Tithe is the existing modifier "Forced Tithes", unchanged. The other six are new Celestial modifiers.
- **A forbidding Edict cannot be broken**: the action does not happen. **A punishing Edict charges its price every
  time.** Where the dungeon also carries Angelic Wardens, which animate when the player violates "divine laws",
  breaking a punishing Edict counts as violating a divine law.
- **The other thirteen Celestial modifiers are not Edicts**: they strengthen the enemy or change the floor rather than
  forbid or charge for one player action. Eternal Chorus also lengthens cooldowns, but only near the chorus and with
  resource regeneration halved; it stays a modifier and is not the Edict of Patience.
- **"Edicts of Power", the empire tree's node, is a different thing** that shares the word.
- The global Edicts this section's opening sentence names (penalties across the whole world) are not designed yet.

Precedents for decrees of this kind: Path of Exile's Ultimatum modifiers ("Drought: Cannot gain Flask Charges";
"Hindering Flasks: Using a Flask Hinders you by 50% for 4 seconds"; mana costs taken as damage) and its map
modifiers ("Players cannot Regenerate Life, Mana or Energy Shield"). They settle the shape, one decree for one
action; which actions and every number are this game's own.

**The Ascendant, Heaven's Wrath's Quest dungeon (its gate).**

- **One more Edict each floor, up to four.** Floor 1 has one active Edict beyond the dungeon's ordinary modifiers,
  floor 2 two, floor 3 three, and floor 4 and every floor after it four. Each new Edict is drawn evenly from the Edicts
  not already active, an Edict among the dungeon's own modifiers being already active. When none is left to draw, no
  further Edict is added. **Drawn evenly, not by weight**: the owner's ruling of 2026-09-07 is that a dungeon
  modifier's Weight is a danger score and never sets how often it is drawn, and every Edict is a modifier. This
  sentence said "by their weights" until the coordinating session corrected it on 2026-10-22. The draw is made once for
  the whole dungeon, so each floor keeps the floor above's Edicts and adds one.
- **Each Edict is 25% stronger a floor deeper, counted from floor 1.** On floor N an active Edict's numbers are
  (1 + 0.25 x (N - 1)) times its base: 25% stronger on floor 2, twice its base on floor 5. (10% a floor until
  2027-01-01: an Edict reaches on the last floor of a short dungeon about what it reached on a long one's.) An Edict's numbers are the ones its
  base effect states (Edict of Silence: how long the silence lasts); an Edict with no number does not scale.
- **Each Edict scales its one number, up to a cap.** Quest dungeons were 20 to 70 floors deep when the caps were set, and on floor 70 an Edict
  was 7.9 times its base, 11.85 on the Core's floor: an Edict of Silence that strong would silence for longer than its
  own 90 second cycle, and skills would never come back. So each scales only the one number its base effect states,
  and is held: the Edict of Silence's silence lasts at most 67.5 seconds of its 90 second cycle; the Edict of
  Temperance withholds at most 90% of healing; the Edict of Patience has no cap; the Edict of Abstinence takes
  at most 100% of the mana cost from health; the Edict of Stillness slows by at most 90%, its 3 seconds fixed; the
  Edict of Vigil smites for at most 50% of maximum health, its 3 seconds fixed; the Edict of Humility does not scale.
  The Edict of Tithe scales all three of its prices together -- a share of health, a potion's charges, and
  materials -- and its 8 angels if it is refused stay fixed; the health price is capped at 50% of maximum health, the
  same cap as the Edict of Vigil's smite, because an uncapped 20% reached 158% at floor 70, which no player could pay;
  the potion-charge and material prices are uncapped, whole numbers rounded half up and never below the base. These
  caps are the coordinating session's, 2026-10-22, under the owner's delegation of the numbers the design leaves
  open.
- **An Edict left on a city is at its base strength**, and so is an Edict in any dungeon that is not an Ascendant.
- **A Heavenly Core on the last floor.** The dungeon is not cleared, and its quest objective not gained, until the
  Core is destroyed. While it stands, the Edicts on the Core's floor are 50% stronger. That is the opening
  sentence's "Edicts are 50% stronger inside gate dungeons", on the Core's floor only.
- **An Edict left on its city.** When its timer runs out and it hits its city, the Ascendant leaves one of its
  active Edicts, drawn at random, at base strength, on that city for 30 days: every dungeon on that city, standing or
  arriving, carries that Edict until the 30 days end. A city carries at most one left Edict; a new hit replaces it and
  restarts the 30 days.

Who decided what. The owner chose the design on 2026-10-19 ("Full plan design"), so its four Edicts, its 10%, its
Core and its 30 days are the owner's. On 2026-10-20 the owner chose, verbatim, "From floor 1", "Core floor only" and
"One at random". That a city carries one left Edict, and that nothing is added when no Edict is left, are the
coordinating session's rulings under the owner's delegation. The design was proposed on 2026-10-16 with Path of
Exile's Delirium (difficulty that rises the further the player goes) and Ultimatum (a modifier that escalates each
round) as its precedents. The simulation approximates the Ascendant with one more average modifier a floor. The game
has the Ascendant since 2026-10-22, with the two Edicts that are already modifiers, its strength, its Heavenly Core
(the floor boss's health, never attacking, sealing the last floor's stairs while it stands) and the Edict left on its
city. The six new Edicts are rows and are built in the game: Temperance, Patience and Stillness since 2026-10-22,
Abstinence, Vigil and Humility since 2026-10-23, each scaled in an Ascendant up to its cap; and since 2026-10-23
breaking a punishing Edict -- Abstinence's payment, Vigil's smite being called, a movement skill under Stillness, a
skill with a cooldown under Patience -- wakes the nearest standing statue of the Angelic Wardens, one for each.

  

## **Chaos Lord (Chaos)**

Chaotic Resolutions mean dungeons can have completely unpredictable outcomes when they resolve. Chaos Fractures spawn environmental hazards and empower enemies. Players must locate and reactivate 8 Pillars of Order to unlock the Chaos Lord's domain.

  

## **The Void**

Void dungeons accumulate void stacks on cities. When stacks reach a threshold, the city is permanently erased from the game world and cannot be reclaimed. Players must complete 5 Sealing Rituals and ultimately defeat the Void Nexus. A death in the Void's Quest dungeon is its timer running out, as in every Quest dungeon, so it adds the same void stacks to the city as that hit would. ("Void countermeasures" were named here until 2026-12-23 and never described; clearing the Void's dungeons, which takes stacks off a city, does that work.)

An ordinary Void dungeon whose timer runs out adds 1, 2 or 3 void stacks to its city, by which third of its depth range it was rolled in, and does no damage to the city's defences or population. At 10 stacks the city is erased. A city that falls with fewer than 10 is not erased and can be retaken, and retaking it clears its stacks. A Void Siege's daily bite is still damage. The Void's Quest dungeon, the Hollow, adds void stacks instead of damage each time its timer runs out: 1 the first time, 2 the second and 3 from then on, and no single hit can erase a city that has fewer than 8 stacks. It has four floors; what the player does on them is described below. (Until 2026-12-23 it had 20 to 50 floors, lost one a day down to half of them, and its hit grew with the floors it had lost.) The owner, 2026-10-16, verbatim: "All void dungeons when they resolve add 1-3 void stacks to a city instead of doing damage to the city or population and at 10 stacks the city is erased. So, maybe Hollow works, but we shouldn't just flat out erase a city if they player can't get to it in time." The thirds and the Siege were ruled by the coordinating session the same day. The retaking was too, and since 2026-12-21 it is the owner's own ruling, verbatim: "They should be able to be retaken, as they weren't consumed by the void. Otherwise you could have one void stack when the city falls and lose it forever." Built in the simulation since 2026-10-18 and in the game since 2026-10-22.

**The screens count the stacks** (2026-12-30). A city's box on the empire map has a line of its own, "Void 4/10", while it holds any. The line of an ordinary Void dungeon says how many stacks it will add, as a Hollow's does. The line about the days a walk took names the stacks each city took and how many it holds now; it names an erased city first, then those that took stacks, because it names only three. An erased city says "erased" on the map, and the city screen says how many stacks it was erased with. No line says more than ten, though the last hit can bring the count to 12. The project owner, 2026-12-26: "I think cities are being "erased by the void" even if they have less than 10 void marks on them." The rule was right and nothing showed the count.

**The Hollow is four floors, and the player holds two seals on each.** The project owner, 2026-12-23, on a page that offered carrying a light or holding seals, verbatim: "I think I like the idea of having to find and hold seals while waves of enemies come at you. The seals should be pretty small so you have to remain on them, like 4m and then your progress drains while you're off of it." And later that evening: "Let's make it so you have to hold the seals for 2 minutes each and send a wave every 30 seconds that gets progressively stronger. If they step off and come back on below a previous wave threshold it doesn't trigger it again." And: "I agree, 2 seals". After playing it, 2026-12-27: "make the seals in void quest dungeons only require 90 seconds. Still 3 waves, but the third wave will happen at the end". (Until 2026-12-30 a seal was held for 120 seconds and had four waves, the first as it was stepped on.) No city or tree upgrade changes the four floors.

- Two seals lie on each floor, apart from each other, from the entrance and from the stairs, each near one of the floor's three lights where there is room. They are on the floor map from the start and may be held in either order. They hold the stairs shut; the last one opens them.
- A seal is a circle 4 meters across. It is held while the middle of the player's body is over it, in a leap too. Only the player holds it: no minion, trap or gadget does, and area of effect does not change its size.
- 90 seconds of standing on it shut it. Off it the progress falls as fast as it rose, down to nothing. A shut seal stays shut for this walk.
- Three waves come for each seal, each of them once, however often the progress falls and rises again: 30 creatures at 30 seconds of progress with at least 2 Heralds, 40 at 60 seconds with at least 4 Heralds, and 50 as the seal shuts, at 90 seconds, with at least 4 Heralds and one Boss. None comes as the seal is first stepped on. They are the floor's own kinds. They climb out of 6, 8 and 10 cracks that open 8 to 12 meters from the seal on all sides, five out of each within two seconds, 1.5 seconds after a mark on the ground, and come straight for the player.
- At most 60 creatures of the waves are alive at once. The others wait below and climb out as soon as there is room; none is lost, the last wave neither, though its seal is shut by then. The seal shuts at 90 seconds whether they are dead or not.
- While a seal is held and no creature of a wave is left, so in its first 30 seconds too, a voidling rises every second, never more than ten alive at once. They pay nothing. They cling and attack as every voidling does. The floor's lights take clinging ones off, and so does a shut seal, as it shuts and from then on.
- Half of an ordinary floor's creatures stand on the floor. The waves come on top of them, with ordinary loot and experience.
- On the last floor the boss sleeps from the start: it does nothing, cannot be hurt and is nobody's target. The last seal wakes it within 2 seconds. Its death ends the dungeon.
- Stepping off a seal or leaving the dungeon costs the city nothing. The city takes void stacks when the dungeon resolves: when its timer runs out, and when the player dies in it. Nothing done on a walk is kept after a death or for the next walk.
- A seal is a slab of black, worn stone let into the floor, with lines carved into it: three rings, channels between them and an eye in the middle, which is open while the seal is. How far it is shut is seen on the seal itself: violet light fills the lines from the rim inward as it is held and runs out again as it is left, reaching a ring as a wave comes; in the last seconds the eye shuts, and a shut seal's lines stay lit, pale and still. The owner, 2026-12-26: "they're just some super bright purple spot. I think we can do better and create an actual texture for it." Over the game stand the number of seals shut and a thin bar for a seal that is neither open nor shut, with a mark where each of the first two waves comes, dark once it has come; the third comes as the bar is full.
- No floor of a Hollow has chasms, which would let the player pass the seals. Four dungeon modifiers are never drawn for one because they keep the player from the seals: Lightforged Walls, Those in the Dark, Supply Lines and, at tier 1, the Demonic Guide. The Reaper is never drawn for one either: the player has to hold a seal, and it does not let them stand. (The project owner, 2026-12-27: "We need to make it so the reaper can't spawn on the void quest dungeons".)

**Every Quest dungeon whose floors are finished one by one pays for each of them**: one item, one rarity below the tier's best, where the floor was finished. That is the Hollow's floors, beside the last seal, and a Rift's floors with an altar, once the altar and the boss have fallen. The last floor pays nothing more, because its boss already drops what the last boss of any dungeon is sure to drop. Death's Quest dungeon is one fight and pays as before. Ruled by the coordinating session, 2026-12-23: four floors give far less loot on the way than the 20 to 50 floors before.

Clearing the Void's dungeons takes void stacks off the city they stand on, while that city stands: clearing an ordinary Void dungeon removes 1, and clearing a Hollow removes 3. A city that has fewer goes to none, never below, and nothing carries over to another city. Only a clear removes them: a dungeon that leaves the map any other way removes none. A city that has fallen keeps its stacks until it is retaken. A city erased by its tenth stack never comes back and has no Fallen City dungeon. The owner, 2026-12-21, verbatim: "I can agree with the how to remove void stacks part, however once a city is lost to the void, it's gone forever. It doesn't get the fallen city dungeon mechanic like the rest do." Built in the game and the simulation.

  

**The Void Nexus is fought in a round black room with five seals at its edge.** The project owner accepted the room, the body and the shape of the fight on 2026-12-21. The room is 36 meters across and nothing else stands in it; each seal is a marked circle of floor 6 meters across. The boss is a black body 7.2 meters tall that stands in the middle on a foot of tentacles: a wide mouth with two rows of teeth and three eyes in it, between two long arms whose hands rest on the floor. That form is the project owner's choice of 2026-12-23; where its files are not in the game, a black and purple golem stands in its place. It turns to face the player, never walks and cannot be pushed. Between its attacks it turns at 120 degrees a second, so a player who dashes past it stands behind it for up to a second and a half; while it winds up an attack it turns just so fast that it looks at the marked place when the blow falls, at most 180 degrees a second (ruled by the coordinating session on 2026-12-23). The way out is in the middle too, and is not there until the boss is dead. From the player's first action to the end of the fight it pulls the player towards the middle at 1 meter a second, and a lit seal stops the pull, as an immunity to crowd control does. Its attacks are each marked on the floor first. Smash, at a player within 6 meters, hits a third of a circle in front of it, and every third Smash hits all the way round it. Black Shot, at a player further away, is one slow ball that flies down a marked lane to the wall. Erase, three times in every 30 seconds, marks a tenth of the room on the player, a wedge from the middle to the wall, which then hurts to stand on for 30 seconds; the floor is never removed, and one lit seal is always left clear of it. Devour hits every 30 seconds, and the boss bar counts down to it. The lit seals flash for 5 seconds, everything in the room is dragged towards the middle at 3.5 meters a second for 2 seconds while the whole floor is marked, and then everything that is not on a lit seal is hit; the boss rests for 3 seconds after it. The seal the player used, or the lit one nearest them if they used none, is then dark for 90 seconds, so two seals are always lit. A dark seal is ordinary floor. An arrow at the edge of the screen points at each lit seal that is out of sight. Devour's hit is 1200% of the boss's weapon damage and meets the player's defenses like any other. On a character at the end of difficulty tier 1 it takes a third of maximum health, 85% on a critical strike, so it does not kill one at full health. At 60% of its health it roars for 2.5 seconds, taking 90% less damage meanwhile, and again at 25%; from the second roar Erase marks a second wedge straight across the room from the first. From 60% of its health its voidlings join: each Devour raises one Voidling out of each dark seal, the seal it has just put out among them, so three at most. It climbs for 1.5 seconds, in which it neither strikes nor clings and can be struck, and then runs at the player. One that reaches the player clings and weakens them as on Void floors, until the player steps on a lit seal, which takes all of them off at once; none clings to a player who stands on one. When the Void Nexus dies its voidlings die with it, those that cling fall off, and none of them pays anything. The pull's speed, Devour's hit and the clinging are the project owner's answers of 2026-12-21. Its loot is moved off the way out, which takes the player on contact. When the fight begins the camera moves back to 12 meters by itself within a second, and at the end, or when the player dies or leaves the room, it returns to where it was; one turn of the mouse wheel during the fight and the distance is the player's own for the rest of it, the end included (the project owner, 2026-12-23). While the Nexus lives the camera also looks at a point between the player and it, at most 2.5 meters from the player and never more than a third of the way, reached and left within 0.6 seconds, so that its eyes are in the picture; the console number `Cataclysm.VoidNexus.CameraLooksTowardIt` at 0 switches that off (the coordinating session, 2027-01-01; not yet seen in the game). No other boss moves the camera. A fight left and loaded again goes on at the player's first action from the second it was saved, with the same seals dark, and from before a Devour's warning if one had begun; its burning wedges are gone. The whole fight is built since 2026-12-22, and since then the Void Nexus is the boss of the Void's arena in a campaign as well as in a practice fight (the console command `Cataclysm.PracticeBoss Void 1`).

  

## **How many objectives each Cataclysm asks for**

One cleared quest dungeon is one objective. The seals, seeds, essences, cores and rituals named above are flavour for one mechanic: clear a quest dungeon, gain one objective, and the enemy capital opens when the count is met. **The count differs per Cataclysm and that is deliberate.**

  

**Ruled 2026-12-06, built 2026-12-07 in the game and the simulation: each count shrinks with the number of Cataclysms
faced.** A Cataclysm asks for
its full count below divided by the square root of the number of Cataclysms the character faces, rounded up. The
project owner chose it on 2026-12-06, after the measurement, verbatim: "Shrinking counts seems like the best probably".
Since the same day each Cataclysm's objectives open that Cataclysm's own boss, and the run is won only when every
active Cataclysm's boss is dead (next section), so a player must meet every active Cataclysm's count.

| Full count | 1 faced | 2 | 3 | 4 | 5 | 6 | 7 | 8 faced |
| --: | --: | --: | --: | --: | --: | --: | --: | --: |
| 10 (Demonic, War, Celestial) | 10 | 8 | 6 | 5 | 5 | 5 | 4 | 4 |
| 8 (Chaos) | 8 | 6 | 5 | 4 | 4 | 4 | 4 | 3 |
| 5 (Death, Pestilence, Famine, The Void) | 5 | 4 | 3 | 3 | 3 | 3 | 2 | 2 |

So at tier 8 a player meets 23 objectives across all eight, against 58 at the full counts. The number faced is the
number of Cataclysms the tier starts with, and a count does not change when another Cataclysm's boss dies: the session
that measured it read it that way, and the coordinating session confirmed it on 2026-12-07. **The counts are built;
the bosses are not yet:** until the per-Cataclysm bosses are built, the game and the simulation still open the one
boss dungeon by the half rule in the next section, at these shrunk counts. The full counts below are each Cataclysm's
design count, the 1 faced column. `docs/DECISIONS.md`, 2026-12-06, "Each Cataclysm's quest count shrinks with the
square root of the Cataclysms faced", has the measurement, and its 2026-12-07 entry the build.

| Cataclysm | Objectives | Stated above as |
| :-- | --: | :-- |
| Demonic | 10 | seal 10 Rifts |
| Death | 5 | collect 5 Seeds of Undeath |
| War | 10 | collect 10 Essences of War |
| Pestilence | 5 | defeat 5 quest dungeons |
| Famine | 5 | defeat 5 quest dungeons |
| Celestial | 10 | seal 10 gates |
| Chaos | 8 | reactivate 8 Pillars of Order |
| The Void | 5 | complete 5 Sealing Rituals |

**Pestilence and The Void are the two this section left without a number**, and the project owner supplied both on 2026-09-06. Pestilence asks for 5 because Famine asks for 5 and the two share the property that the penalty worsens the longer quest dungeons stand -- the plague drains population daily and fallen cities spread it. The Void asks for 5 because a Void-erased city is permanently removed and cannot be reclaimed, which is the only unrecoverable loss in the game, and a short campaign limits how much of the map is destroyed for good.

**What this does not fix.** How often a Quest dungeon spawns is a separate rule, and the owner ruled it should depend on the Cataclysm rather than being one number. That rule is not derived here.

  

## **How many Cataclysms must be finished to unlock the Cataclysm dungeon**

**Ruled 2026-12-06, built 2026-12-09 in the simulation and the game: each Cataclysm's objectives open only that
Cataclysm's boss, and the run is won when every active Cataclysm's boss is dead.** It replaces the half rule below and
the order of the arenas in the next section. The project owner, 2026-12-06, verbatim:

> Or, we can make it so you can only fight the bosses of the quests you've cleared and then that type of quest dungeon stops spawning and the current ones are defeated and the dungeons and mobs stop rolling modifiers from that cataclysm?

The owner then chose, from options the coordinating session wrote (their labels, not the owner's own words;
"(Recommended)" marks the option that session recommended):

- **Clearing a Cataclysm's quest objectives opens only that Cataclysm's boss** ("When its boss dies (Recommended)").
- **When that boss dies, that Cataclysm stops** ("All its dungeons (Recommended)"): it sends no more dungeons of any
  kind, every standing dungeon it sent is removed, and its dungeon modifiers and its enemies leave every dungeon's mix
  ("Enemy Modifiers" and "Dungeon Modifiers").
- **The run is won when every active Cataclysm's boss is dead** ("Beat every active boss (Recommended)"). Each boss is
  fought in its own arena, in any order the player unlocks them.
- **How many objectives each Cataclysm asks for was measured first** ("Measure first (Recommended)"). The owner
  then chose the shrinking counts in the section above.

**What was built on 2026-12-09** (per-Cataclysm bosses, slices S2 to S4; the coordinating session's rulings of 2026-12-07
and 2026-12-09, `docs/DECISIONS.md`):

- **One boss dungeon for each Cataclysm, opened by the quest clear that finishes that Cataclysm.** It is sent by that
  Cataclysm and holds one arena, that Cataclysm's own. It stands on no city and never resolves.
- **It is 125 floors deep and nothing deepens it.** 125 is what an arena is scored and paid as. Walking it costs one
  day for its one arena. The ordinary dungeons defeated no longer add floors to it.
- **Its boss's death stops its Cataclysm.** That Cataclysm sends nothing more, every standing dungeon it sent is
  removed, and its dungeon modifiers leave the pool. The run is won when the last Cataclysm still active is stopped.
- **The pay of one boss dungeon is divided between the Cataclysms faced.** Each boss clear pays floor(125 / faced)
  floors of gold, and the clear that wins the run pays the remainder too, so a run that kills every boss is paid
  exactly 125. Each boss clear pays 25 x (Cataclysms this clear stops) / faced empire points, which is 25 / faced for
  a per-Cataclysm boss.
- **Only the boss whose death wins the run is at the Cataclysm Boss rung and drops the hoard.** Every earlier boss is
  at the Boss rung and drops what any boss drops.
- **A won run records every boss it killed**, and each first defeat pays its passive points. A lost run is unchanged:
  it records no boss and pays no points.
- **The empire map shows one boss box.** With several bosses standing, the box names the boss it shows ("Boss 1 of 2:
  Death"); a press on it shows the next, and Walk, under it, enters the one shown.
- **A saved boss dungeon from before the change is not converted.** Its clear stops every Cataclysm in its arenas, so
  an old save's boss of every arena still wins the run.

**The half rule, built from 2026-09-06 and retired on 2026-12-09, when the ruling above was built:**

A character faces more than one Cataclysm from difficulty tier 2 onwards, and all eight at tier 8. **To unlock the Cataclysm dungeon, meet the quest objectives of half of the Cataclysms you are facing, rounded up (retired on 2026-12-09: the ruling of 2026-12-06 above replaced it).** The project owner ruled it on 2026-09-06, verbatim:

> what if we did something a bit more creative. For instance something like, you have to meet the quest objectives for half of the cataclysms you're facing in order to unlock the cataclysm dungeon. So if you're facing 4, you have to complete 2 quests, 8 would be 4. For odd numbers do something like 3 you need 2, 5 you need 3, 7 you need 4? Since what quest dungeons spawn during a surge, if any, is random, this might make it a bit more interesting.

| Cataclysms faced | Must be finished |
| --: | --: |
| 1 | 1 |
| 2 | 1 |
| 3 | 2 |
| 4 | 2 |
| 5 | 3 |
| 6 | 3 |
| 7 | 4 |
| 8 | 4 |

At one Cataclysm the rule gives one, so it reduces to the single count the table above already states.

**Which half is whichever the player finishes first.** The owner's reason for the rule is that what quest dungeons a surge lands is random, so a player pursues whatever the map offers rather than working through a fixed list. There is no step at which a set is chosen and no penalty for finishing more than the requirement.

**The individual counts stay meaningful, which is the point.** Facing all eight, the four cheapest -- Death, Pestilence, Famine and The Void, at 5 each -- total 20 quest dungeons, and the four dearest -- Demonic, War and Celestial at 10 and Chaos at 8 -- total 38. So the real requirement is somewhere between 20 and 38 depending on what the player is offered and what they take, against 58 if the eight counts were simply added together.

**What this does not settle.** Whether an already-unlocked Cataclysm dungeon re-locks if the number of active Cataclysms rises mid-run. A run is played at a fixed difficulty tier and the tier is what sets the count, so the situation does not arise today.

**Where it stands once earned: on no city.** The project owner decided it on 2026-11-02, verbatim: "On no city (Recommended)". The boss dungeon opens the moment the requirement is met, on the quest dungeon clear that meets it, and once a run. The empire map shows a marker for it that the player enters from. It never bites a city and no timer runs on it, so it cannot resolve; it stays until the player defeats it, or until a Last Stand moves it to the Pillar. Its depth is a roll of 100 to 150 floors plus one floor for every ordinary dungeon defeated in the run, before it opened and after (see Dungeon Basics). It is sent by the newest of the Cataclysms the player faces, and it is never a Cow Level or a Siege. **Since 2026-12-09 each Cataclysm has its own boss dungeon**, sent by that Cataclysm, opened on the quest clear that finishes it, and 125 floors deep with nothing added ("What was built on 2026-12-09", above). Issue [#1324](https://github.com/sdubois777/Cataclysm/issues/1324).

  

**Ruled 2026-12-02 and 2026-12-04, not yet built (#3037): its depth is replaced by one boss arena per active Cataclysm**, the newest Cataclysm's boss last (that order is replaced by the ruling of 2026-12-06 in the next section: any order), and the ordinary dungeons defeated become contributions to those bosses instead of floors. Where it stands, when it opens and who sends it are unchanged. See the next section.

  

## **The Cataclysm dungeon as boss arenas (ruled 2026-12-02 and 2026-12-04, not yet built, #3037)**

**This section is ruled design that is not built yet.** The game and the simulation still build the 100 to 150 floor
Cataclysm dungeon described in "Dungeon Basics", "Last Stand" and "The Final Fight Is Never Safe, and That Is
Deliberate", and the measured figures in those sections describe that floor dungeon. They stay until the simulation
and the game are changed together and re-measured (issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037)). Where this section and those differ, this section is
the design. The full reasoning, the sources and the measurements are in `docs/Proposal_Cataclysm_Boss_Room.md`; the
Demonic Cataclysm's own fight is in "The Psyker, the Demonic Cataclysm's boss" under "Hell on Earth (Demonic)".

**Ruled 2026-12-06, built 2026-12-09: one arena per Cataclysm, each opened by that Cataclysm's own objectives and
fought on its own, in any order.** It replaces the first two bullets under "The arenas" below (the arenas fought in sequence,
the oldest Cataclysm's boss first and the newest's last) and the half rule in the section above. See the ruling at the
top of that section. The rest of this section was written for one sealed sequence, and these parts of it are not
settled for separate arenas: which rung each boss holds, since the rung went by position; whether the door seals and
health carries between arenas; which arena's boss drops the hoard, since only the last did; the Last Stand as arenas;
the risk constants `M`, which were set for the sequence; and how a saved Cataclysm dungeon is converted on load.
**Settled when it was built, 2026-12-09:** the rung and the hoard go to the boss whose death wins the run, and a saved
Cataclysm dungeon is not converted (see "What was built on 2026-12-09" in the section above). The door, health between
arenas, the Last Stand as arenas and the constants `M` are not changed by it.

**Why.** The project owner, 2026-12-04, verbatim: "Yeah we should get that cataclysm dungeon change in. 100+ floor
dungeons are not fun to play." Measured on 2026-12-02, about seven tenths of the risk of dying in today's Cataclysm
dungeon at a tier's ceiling comes from walking its floors, not from the boss, and the floors that ordinary dungeons
add are about one in fifteen of its depth.

### **The arenas**

- **Replaced 2026-12-06 (above), for the next two bullets: the arenas are not fought in sequence.**
- **One arena per active Cataclysm**, fought in sequence (replaced by the ruling of 2026-12-06 above: in any order, each opened by its own Cataclysm's objectives): one at tier 1, eight at tier 8. On 2026-12-02 the
  project owner chose "One per active Cataclysm (Rec.)". That and the other choices this section quotes from that day
  are the labels of options the coordinating session wrote and the owner picked, not the owner's own words; "(Rec.)"
  marks the option the coordinating session recommended. Each arena is one room, not a floor to walk: the player
  enters, the boss is there, and the door seals until one of them dies.
- **The oldest Cataclysm's boss first, the newest's last (replaced by the ruling of 2026-12-06 above: any order).** The last arena holds a boss at the Cataclysm Boss rung;
  the arenas before it hold bosses at the Boss rung.
- **Every arena's boss holds 1.75 times the health its rung gives at tier 1, 4.44 times at tier 2, and 3.94, 5.5, 5.9,
  6.2, 6.55 and 6.7 times at tiers 3 to 8**, before what the player's clearing gives it (below), **and its attack damage
  is multiplied by 0.053 at tier 1, 0.05 at tier 2, and 0.0234, 0.0191, 0.0198, 0.0204, 0.0207 and 0.0207 at tiers 3
  to 8**. Tiers 2 to 8 were re-fitted from the owner's play on 2026-12-30. The project owner, 2026-12-27: "It feels like
  i'm just breezing through 3 and 4. Same with the bosses." The tier 2 bosses lasted 44 to 61 seconds, tier 3's 23 to 50,
  tier 4's 14 to 26, and from tier 2 on their own blows took at most 3% of the owner's pool. The health is sized for a
  fight of about 1.7 to 2.4 minutes at tier 2, 1.3 to 2.8 at tier 3 and 1.2 to 2.3 at tier 4, against the damage of the
  owner's characters; the tiers after 4 follow the fit's own rise, unplayed. The damage is sized so that a plain hit
  rises from tier to tier as an ordinary enemy's does.
- **War's Warlord takes six tenths of the health multiple from tier 2 on**, because its shield and its guard already make
  its fight the longest: 90 seconds at tier 4 where the other bosses took 14 to 26. With it that fight is about 4 minutes
  40 seconds, and with all of it 7 minutes 47 seconds. At tier 2 all of it would be 183,911 health.
- **What stood before 2026-12-30.** 1.89 times the health at tier 2 and 2.32, 2.65, 2.83, 2.99, 3.16 and 3.24 at tiers 3 to
  8; 0.00807 times the damage at tier 2 and 0.00956, 0.0105, 0.0109, 0.0112, 0.0114 and 0.0114 at tiers 3 to 8. Tiers 3 to
  8 were scaled from tier 2 on 2026-12-21; five times the health and an unmoved damage until then, which made tier 3's
  boss hit 441 times tier 2's. The tier 2 figures are the coordinating session's of
  2026-12-19, made with tier 2's lower enemy damage. Its damage follows the end-of-tier rule: the tier 2 boss is as
  dangerous to the character that has finished tier 2 as tier 1's boss is to the character that has finished tier 1,
  measured by its biggest critical blow as a share of that character's health, so it hits about 1.44 times as hard as
  tier 1's. The project owner, 2026-12-19: "the t2 boss definitely should be hitting harder than a t1 boss as you'll be
  gearing up through the tier." Its health, 1.89 until 2026-12-30, was tier 1's ratio to the tier's own Common Imp on the
  boss floor and was held there rather than fitted by that rule (`docs/DECISIONS.md`, 2026-12-19). Its damage multiple was 0.0946 until
  2026-12-20, when tier 2's ordinary damage rose 11.7 times and the multiple fell so that its plain hit stays where it
  was (`docs/DECISIONS.md`, 2026-12-20). The tier 1 figures are the project owner's rulings of 2026-12-18, after their tier 1
  end-game character lost the Death boss fight without landing anything on its health: "Cut to x1.75 at tier 1, but
  bosses keep rolling random modifiers", and "Keep crits, and lower damage so even a critical big hit lands about
  85%. A normal big hit then lands about 35%, so it takes three normal big hits to kill, not two." The 1.75 and the
  0.053 are fitted to that one character (`docs/DECISIONS.md`, 2026-12-18). The five: ruled by the coordinating session on 2026-12-05 under the project owner's delegation, after the owner
  played the Psyker: "I did the boss fight, and it was extremely easy. That guy needs a lot more health", and chose "About 3 minutes (Recommended)" for
  the fight's length. It holds in every arena of every Cataclysm, at both rungs. So Death's boss, The Cursed Abomination
  in the graveyard, holds it, and so does the plain Gatekeeper standing in for War's boss, which takes the plain
  Gatekeeper's fight from about 21 seconds to an estimated 105.
- **The door seals at the first arena**, and the player cannot leave to the capital between arenas (ruled by the
  coordinating session, 2026-12-02). Health and potion charges carry from one arena to the next.
- **The day count does not matter.** The owner, 2026-12-04, verbatim: "the day count for a cataclysm dungeon doesn't
  matter. Either you beat it and move to the next tier, or you lose and have to restart that tier". The run ends on
  the boss fight, won (the next tier) or lost (the tier restarts, issue
  [#3034](https://github.com/sdubois777/Cataclysm/issues/3034)), so no rule here sets how many days the arenas take.
- **Every Cataclysm boss has at least one phase change, after which it adds an attack**, as Path of Exile 2's Xesht
  does at half its health. A phase adds and never takes away.
- **Who the bosses are.** Demonic's is the Psyker (below), Death's is the Cursed Abomination and War's is the
  Warlord. The Abomination fights there in its full form since 2027-01-01, a quarter larger than in a lair: the graveyard's fight
  with attacks of its own body (`docs/Proposal_Death_Cataclysm_Boss.md`). The project owner, 2026-12-24, verbatim: "Yeah the abomination should replace the gatekeeper in that fight. You
  can change the fight itself to make more sense if needed". Until another Cataclysm has its own, the plain Gatekeeper stands in for it, belonging to the Cataclysm it
  stands in for. The Void's is the Void Nexus, in a campaign too since 2026-12-22.

### **What the player's clearing gives the bosses**

**Every ordinary dungeon defeated is one contribution to the boss of the Cataclysm that sent it**, in place of one
floor. Retaken Dungeon Cities do not count. **Every Quest dungeon defeated takes one contribution off again** (the
project owner, 2026-12-23): the newest one its own Cataclysm sent, whatever its sub-type, with all that the
contribution gave, its item quantity included. When its Cataclysm has none, it takes the next one instead: that ordinary
dungeon does not strengthen the boss, so the order of clearing does not matter. It never takes another Cataclysm's, nor one whose sender an old save did not record. The empire map says so
after the clear: "It took the strength of one ordinary dungeon off the last boss of Death.", or "The next ordinary dungeon
of Death will not strengthen its last boss."; the city screen says it before the dungeon is entered. The project owner's lean in
#3037 was that
dungeons defeated give "the boss health/damage/etc. Maybe a different stat based on what type of dungeon contributed."
**Each contribution is sized to be worth +2% of the boss's danger**, and the defeated dungeon's sub-type decides the
form it takes:

| Sub-type of the defeated dungeon | What one contribution does to its Cataclysm's boss |
| :-- | :-- |
| Elite | +2% maximum health |
| Sacrificial | +2% damage |
| Timed | +2% attack and cast speed |
| Siege | +4% armour, judged about equal to +2% health against a player with no armour penetration; to be measured |
| Horde | One more creature per call for every 4 Horde contributions; a boss that calls nothing takes +2% health instead |
| Volatile | One more enemy modifier for every 4 Volatile contributions, from its Cataclysm's column and the Generic one |
| Cow Level | No strength: +10% item quantity from that boss (ruled by the coordinating session, 2026-12-02) |

- **Every 5 contributions to one boss, of any sub-type, raise it one ability level, up to 4.** Each level
  strengthens one of that boss's attacks, chosen when its attacks are designed.
- **Every contribution also adds +2% item quantity to its boss's drops.**
- **The empire map's marker for the Cataclysm dungeon lists each arena's boss and what it has taken**, in the
  brief shown when the marker is pressed, for example "health +15% from 7 Elite dungeons". **The growth compounds**,
  as the fight applies it: 7 Elite contributions are 1.02 to the 7th power, 1.149, shown rounded as +15% and not as
  7 × 2% = +14%. Built in slice S7 of issue [#3037](https://github.com/sdubois777/Cataclysm/issues/3037)
  (2026-12-05); how the brief words each sub-type is in `docs/DECISIONS.md`, and
  `tools/tests/test_the_boss_marker_example_compounds.py` holds this example to the growth.
- The +2%, the 5 and the 4 are proposals for tuning after play.

### **The Last Stand as arenas**

When a clear path opens to the capital the Cataclysm dungeon moves to the Pillar, as "Last Stand" describes, and is
the same arena sequence. Its terms that are floors today become contributions at the same counts: 25 flat, spread
evenly over the arenas, raising health and damage equally; 5 of the absorbed dungeon's sub-type, to its sender's
boss, for each dungeon absorbed; and 4 for each city already lost, spread as the flat 25 are. The power increase per
city lost is unchanged, and the Last Stand still takes none of the earned contributions. **From tier 2 the
contributions are limited by tier: 10, 20, 25, 28, 44, 60 and 75 at tiers 2 to 8.** Tier 1 has no limit.

### **A death in an arena ends the run**

**A death in any arena of the Cataclysm dungeon, or of the Last Stand, ends the run as failed**, as "Ending a Run"
says of the Cataclysm boss dungeon today. The project owner ruled on 2026-12-02 that this is built with the arenas,
choosing "With the boss room (Rec.)". Built on 2026-12-04 for the Cataclysm dungeon (issue
[#3034](https://github.com/sdubois777/Cataclysm/issues/3034)); the Last Stand is not built yet (issue #43).

### **How hard the arenas are**

On 2026-12-02 the project owner chose **"Keep today's win rate"**. Each arena's death chance is
`min(0.95, 0.01 × M × (D − 1))`, where `D` is today's Overwhelm damage multiplier against the last-floor boss of a
125-floor Cataclysm dungeon, times 1.02 for each contribution, and `M` is the arena's risk constant:

| Constant | Value |
| :-- | :-- |
| The last arena's `M` | 30 at every tier |
| The earlier arenas' `M` | 25 at tier 2, 15 at tiers 3 to 8 |
| The Last Stand's contribution limit | 10, 20, 25, 28, 44, 60, 75 at tiers 2 to 8; none at tier 1 |

**`M` = 30 was ruled by the coordinating session on 2026-12-04, under the project owner's delegation of numbers.**
Measured over 1,000 simulated campaigns at tier 1, a player with no empire tree under the `triage` policy wins 31.5%
of them with the arenas, against 29.8% with today's floors; at `M` = 27 it was 35.0%. With the arenas, a fully
invested Explorer's campaign win rate falls at every step from tier 1 to tier 8, as the project owner ruled on
2026-10-30, reaching 2.1% at tier 8. That Explorer's tier 1 rate is 40.3% with the arenas against 50.3% today.

**What it costs a player at the top of their tier.** Against the earned boss, with 9 contributions at tier 1 and 4
above, a player at their tier's maximum Power Score dies in 36.0% of attempts at tier 1, 43.0% at tier 2, 44.6% at
tier 3, 52.2% at tier 4, 57.7% at tier 5, 62.9% at tier 6, 68.3% at tier 7 and 71.9% at tier 8. The project owner
accepted the figures at `M` = 27, 32%, 50% and 71% at tiers 1, 4 and 8, choosing "Yes, acceptable"; these are the
figures at the ruled `M` = 30. They replace the band stated in "The Final Fight Is Never Safe, and That Is
Deliberate" once the arenas are built.

### **What the bosses drop in place of the floors**

On 2026-12-02 the project owner chose "Bosses drop more (Rec.)", then "Fewer, better items". **The last arena's
boss drops a hoard of items of the tier's best rarity, some of them guaranteed upgrades, on top of its
ordinary drops and its next-tier piece, and 1,685 crafting materials.** No gold: the run ends at the fight (ruled by
the coordinating session).

| Difficulty tier | Hoard: items of the tier's best rarity | Of which guaranteed upgrades |
| :-: | :-: | :-: |
| 1 | 8 | 3 |
| 2 | 8 | 3 |
| 3 | 8 | 2 |
| 4 | 3 | 1 |
| 5 | 1 | 1 |
| 6 | 2 | 1 |
| 7 | 2 | 1 |
| 8 | 2 | 1 |

- **How the counts were set.** By the merchant's price ladder of 2026-11-22 (replaced on 2026-12-17 by a price per
  affix tier, enchantment and upgrade level), on which one item of a rung is worth two of the rung below, each count is what today's 125 floors pay in their two highest droppable rarities at 45% of creatures
  killed, counted in items of the best rarity, rounded, at least 1 and at most 8. `sim/analyse_boss_room_loot.py`
  computes it. At tiers 1 to 3 the cap of 8 holds the count well below the floors' value, and the guaranteed upgrades
  stand in for the rest. 1,685 materials is what the floors drop at that kill share.
- **A guaranteed upgrade** is a piece for the player's weakest slot, compared by the Power Score's gear term: rarity
  (1 Everyday to 8 Cataclysmic) times one plus the upgrade level. It drops at the hoard's rarity, at the lowest upgrade
  level, from that rarity's gate up to +10, whose gear term is strictly above the worn piece's. Each upgrade takes the
  next weakest slot, and no slot twice; an empty slot is the weakest; gems are not compared. A weapon slot's upgrade is
  of the worn weapon's own type, and an empty one's any weapon. Where no slot can be beaten, the piece is an ordinary
  hoard item. Ruled by the coordinating session on 2026-12-04 (`docs/DECISIONS.md`). **It replaces a rule this document
  gave until then**, "rolled until it beats that piece's Power Score, at most ten rolls", which could not work: what a
  piece rolled does not enter its Power Score, and every drop arrives at its rarity's gate, so every roll scores the
  same.
- **Rarity stays at the tier's best rung.** Only the next-tier piece goes above it.
- **Contributions add items.** Each contribution the last arena holds adds 2% to the hoard's item count and each Cow
  Level contribution a further 10%, added and not compounded, the count rounded down once after adding. The cap of 8
  holds the base count only; the extra items are ordinary hoard items. At tier 1, 9 contributions with no sub-type give
  8 x 1.18 = 9.44, so 9 items, 3 of them upgrades. Ruled by the coordinating session on 2026-12-04.
- **The materials are the floors' mix**: each creature rarity's share of the 1,685 rolled at that rarity's own magic
  find and the difficulty tier's cap, upgrade stones included, and each kind lies in one stack.
- **Nothing else reaches the hoard**: no loot quantity, no magic find of the player's, no city reward and no Power Score
  gap. An earlier arena's boss drops none.

### **A save made before the arenas loads after them**

The project owner, 2026-12-04, verbatim: "alright, I wont start the cataclysm dungeon right now then. I'd rather wait
for the new boss fight. Hopefully you can preserve my save with that change". Ruled by the coordinating session the
same day:

- **The arenas raise no save version.** Since 2026-11-27 a save of an older version is refused outright (issue
  [#2928](https://github.com/sdubois777/Cataclysm/issues/2928)), so a raised version is the one change that certainly
  loses a save. New fields are added so that a field missing from a file keeps its default.
- **A Cataclysm dungeon saved in today's shape becomes the arena sequence when it loads (open since the ruling of 2026-12-06 above replaced the sequence)**: one arena per active
  Cataclysm, the newest last. It is converted once, on load, and saved in the new shape after.
- **A save in the new shape loads and saves again unchanged.**

# **XII. Progression System**

## **Character Leveling**

The max level is 100. Players earn experience by killing dungeon enemies and defeating bosses. Per level: 1 passive skill point and 1 attribute point. Every 10 levels: 5 bonus passive points. Defeating a unique Cataclysm boss for the first time: 10 bonus passive points.

**A character earns these points, spends them into a class tree, and receives
what 26 of the 293 nodes grant.** A node's numbers are authored in the
`Passive Effects` sheet of `All_Things_Cataclysm.xlsx`, keyed by node, giving the
stat, the bucket and the value per point.

**The other 267 nodes grant nothing, and they are not waiting on typing.** Most
are not stat modifiers under any authoring scheme: they generate a class
resource, add a second effect at a threshold of points, apply only inside a timed
condition, or change a rule outright. Issue #939 measures the gap group by group
and gives the order in which each is worth building. The 60 keystones and the 16
capstone options are the largest part and each is its own piece of behaviour.

**Reaching the 230 passive point budget requires killing every unique Cataclysm
boss once, and that is deliberate.** Levelling to 100 gives 150 — one a level plus
five every ten levels — and the boss kills give the other 80. A character that
never fights a Cataclysm boss tops out at 150 and never reaches the budget the
class trees are designed against. 230 is a ceiling that is earned, not a figure
every character arrives at.

  

## **The Experience Curve**

**An enemy's Enemy Score IS the experience it grants.** Nothing separate is stored or tuned. Section X already builds Enemy Score from the difficulty tier, the dungeon type and sub-type, how deep the floor is, the enemy's rarity and the floor's modifiers, so all of those already move what a kill is worth. **A kill grants four thirds of that score, since 2027-01-01**, when dungeons became 5, 10 and 15 floors deep and a campaign came to hold fewer floors. On the last floor of a 21-floor Basic dungeon, one creature averaged over the rarities that actually spawn there is worth 516 at difficulty tier 1 and 8,479 at tier 8.

**Levels 2 to 7 are the opening: each costs 40 times what Path of Exile charges for the same level. Level 2 costs 21,000.**

  

| Level | Path of Exile | Costs | Cumulative |
| :-: | --: | --: | --: |
| 2 | 525 | 21,000 | 21,000 |
| 3 | 1,235 | 49,400 | 70,400 |
| 4 | 2,021 | 80,840 | 151,240 |
| 5 | 3,403 | 136,120 | 287,360 |
| 6 | 5,002 | 200,080 | 487,440 |
| 7 | 7,138 | 285,520 | 772,960 |

  

A character starts at level 1, and the first levels are cheap so that a new character gains several levels in its first dungeon, as a character does in Path of Exile's first areas. Path of Exile's published experience table gives the shape, first costs a small share of later ones and rising steeply; the scale of 40 is a judgement, set so a character killing half of each floor's creatures reached level 4 over a first dungeon of 7 or 8 floors, and level 5 or 6 if it killed them all; over the five floors a first dungeon has since 2027-01-01, at a third more for each kill, it still reaches level 4. What share of a floor a player really kills has not been measured. The opening ends at level 7 because level 8 is the first level the curve below prices for less than 40 times Path of Exile's own.

  

**From level 8, a level costs 8.2% more than the level below it, on a curve anchored at 230,000 for level 2.**

  

    cost of level L = 230,000 × 1.082 ^ (L − 2),    for L from 8 to 100

  

| Level | Costs | Cumulative |
| :-: | --: | --: |
| 2 | 21,000 | 21,000 |
| 10 | 432,062 | 1,973,395 |
| 25 | 1,409,142 | 14,866,091 |
| 50 | 10,107,328 | 129,639,712 |
| 75 | 72,496,639 | 952,874,282 |
| 90 | 236,443,176 | 3,116,168,829 |
| 100 | 519,995,268 | 6,857,673,266 |

  

The opening takes 922,836 off the climb, 0.013% of it, and moves no figure below.

  

**The whole climb is eight campaigns, one at each difficulty tier.** A run is played at a fixed tier, so a player does not move up the tiers inside a run; they finish a campaign and start the next one higher. A campaign is about 47 dungeons and a dungeon averages 21 floors, the last boss's dungeon counted in, so reaching level 100 is about **376 dungeons and 263 hours** at 2 minutes a floor with an endgame build. That is the figure for a player who clears every floor; a player who runs for the stairs takes longer.

  

**The rate is Path of Exile's, not an invented one.** That game publishes its whole experience table, and the share of the climb to level 100 spent between levels 90 and 100 — which is 45.50% — is what fixes the rate at 8.2%. The other two checkpoints then agree without being fitted: 1.90% of the climb is spent by level 50 against their 1.28%, and the last level alone is 7.58% against their 7.47%.

  

**The character out-levels the early difficulty tiers, and this is deliberate.** It reaches level 41 by the end of the tier 1 campaign, where the design's own reference progression expects 12.5. The lead shrinks every tier, because level stops at 100 while the tier being entered keeps rising, so the effect is confined to the opening. Every ARPG in the genre has this shape. The alternative, a rate flat enough to keep level in step with the tier, costs over four whole dungeons for level 2.

  

| End of tier | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| :-- | :-: | :-: | :-: | :-: | :-: | :-: | :-: | :-: |
| Character level | 41 | 59 | 70 | 79 | 85 | 91 | 95 | 100 |

  

| Entering tier | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
| :-- | --: | --: | --: | --: | --: | --: | --: |
| at character level | 41 | 59 | 70 | 79 | 85 | 91 | 95 |
| share of the tier's starting power carried in from level alone | 106% | 67% | 46% | 36% | 28% | 22% | 19% |

  

`sim/analyse_experience_curve.py` computes every figure above from the Enemy Score model, the dungeon floor ranges and the enemy rarity spawn weights. `docs/DECISIONS.md` carries the reasoning and the two shapes that were measured and rejected.

  
## **Power Score Ranges by Tier**

| Tier | Expected Power Score Range |
| :-: | :-: |
| T1 | 0 — 385 |
| T2 | 386 — 883 |
| T3 | 884 — 1,508 |
| T4 | 1,509 — 2,225 |
| T5 | 2,226 — 3,078 |
| T6 | 3,079 — 4,057 |
| T7 | 4,058 — 5,120 |
| T8 | 5,121 — 6,327 |

  

## **Roguelike Meta Progression**

Empire upgrade points are earned by defeating dungeons and persist through all runs including failures. The empire upgrade tree provides permanent bonuses to city defenses, dungeon parameters, and empire management. This system ensures every run — even a failed one — makes the next attempt slightly stronger, rewarding persistence without making early runs trivial.

**How many points a dungeon defeat is worth depends on how much population is
still alive**, so a run that holds its cities feeds the tree faster than one
that lets them fall. That is the between-run reward for defending the empire.
The Empire-Wide Upgrades section states the rule in full and says which parts of
its shape are not yet fixed.

**The tree persists across characters as well as across runs, within one
lethality mode.** It belongs to the account, so a new character inherits it —
but only from characters in the same mode. Standard, Hardcore and Heretic each
have their own tree, and a character starting in a mode the account has not
played before starts that tree from nothing. The one exception is a Solo
Self-Found character, which has its own tree and inherits nothing from the
account and nothing from another Solo Self-Found character either. Every Solo
Self-Found character starts its tree from nothing. The Empire-Wide Upgrades
section states the rule in full.

**So "no run is wasted" means no run within a mode is wasted.** Every run feeds
the tree of the mode it was played in, whether it was won or lost. What a run
never does is feed a different mode's tree. No run feeds nothing: nothing that
happens in play destroys the tree a run built, in any mode. The only thing that
destroys a tree is the player deleting the Solo Self-Found character that owns
it, which is their own act and not an outcome of play.

  

# **XIII. User Interface and User Experience**

## **Key Screens**

  - Login / Character select / Character creator
  - Main Empire Overview — shows all cities, active dungeons (on each city how many, and the days until the first of them hits), next surge timer, empire status
  - City screen — upgrades, defenses, population, active dungeons per city
  - Dungeon screen — dungeon details, modifiers, floor count, resolve timer, consequence
  - Player Equipment / Inventory / Stat Sheet
  - Passive Tree viewer (class trees + empire tree)
  - Blacksmith / Jeweler / Enchanter / Trainer screens
  - Marketplace / Auction House
  - Settings / Accessibility

### **The dungeon screen's layout**

The project owner's mockup of 2026-11-28, made in Canva: [`docs/ui/dungeon_selection_mockup.webp`](ui/dungeon_selection_mockup.webp). It is the target look for the dungeon screen. **It is not scheduled**: the owner said on giving it that interface work is not on the agenda soon.

Top to bottom, it shows:

- the title **Dungeon Selection**, and the dungeon's name under it;
- the dungeon's **type** and **subtype**;
- its **modifiers**, as coloured tags with an icon each;
- its **floor count**;
- **time to run**, in days: the walk time after the empire tree's nodes, which is not the floor count once a player has shortened it (`UCataclysmEmpireRun::EffectiveWalkDaysFor`);
- **resolution**, in days: the resolve timer;
- a **City Damage** panel: the damage to the city and its population if the dungeon resolves, a **threat level** of up to six marks, and a bar from Low through Moderate and High to Catastrophic;
- three buttons: **Intel** on the left, **Prepare Expedition** in the middle, **Party** on the right.

**Not yet decided:** what Intel and Party open, and how the threat level and the bar's four bands are worked out from the damage. Those are for the owner when the screen is built.

  

## **HUD Elements**

  - Empire status bar — active dungeon count, next surge countdown, cities at risk
  - Player resource bars — HP, Mana, Fervour. **A bar says when a rule counts another figure than the pool holds**, as ", counts as N" behind it. Health owed counts as missing under the Masochist's Deficit: the bar draws the owed part in a shade of its own and reads "350 / 500, counts as 225". Fervour counts for more than the pool holds with Low Life, Chained Souls or Full Lantern
  - **The energy shield bar and its absorb.** A temporary absorb is drawn as a second segment at the bar's right-hand end. Its figures name where it came from: the part leech overheal put there reads "overleech" and the rest "absorb", as "85 / 85  +1084 overleech  +200 absorb". A character whose critical strikes (the Berserker's Thick Skin) or whose healing without room (the Masochist's Glutton) also fill that part sees "barrier" in place of "overleech", and the pop-up says how long after a critical strike or after such healing it is kept. With the cursor on the bar, a pop-up gives each part, the leech part's cap and decay, and that damage takes the absorb first, before energy shield and health. The leech part is named by the passive node or capstone option granting its cap, such as Open Wounds. The rest is named as coming from your enchantments; the overheal part and a timed shield's part are not told apart, because nothing records which added what. Issue #3035, from the owner's report of 2026-12-02; the word "overleech" is a judgement.
  - Active skill slots with cooldown indicators. A skill that health may pay for, in part or whole, is shown as usable while the health is there, and its pop-up says what it takes
  - Each slot shows its skill's picture, and the skills page shows the same picture on the skill's button. A locked skill's picture is grey and dark with a small lock; one that cannot be paid for is half as bright and dark blue; the cooldown sweeps over it. The name stands in the pop-up, and under the box only for a skill without a picture and for a slot turned into a trap or a gadget
  - Minimap with dungeon overlay. **The dungeon overlay is built** (below); the minimap in a corner is not.

  

### **The floor map on Tab**

From the owner's playtest of 2026-11-21: "Tab brings up a map overlay so you can make sure you aren't running in circles". Issue #2805.

  

**Tab shows a map of the current floor over the game, and Tab again hides it. The game keeps running underneath**, as Diablo II's Automap does: "Note that gameplay doesn't stop when you bring up the Automap".

  

- **It shows where the player has been.** A cell is seen when it is within 3 cells (12 metres) of the player's cell and a straight line on the grid reaches it without crossing a wall. What has been seen is kept for the floor and lost with it; it is not saved.
- **It marks the player**, at its centre, pointing the way they face, **and the stairs down** once their cell has been seen. Stairs beyond the map's edge are marked on the edge, in their direction.
- **It marks no creatures.** The owner chose "No enemies" on 2026-11-21: the map is for not running in circles. Two nodes of the empire tree are the exception, since 2027-01-01: Marked Prey's one enemy and, once 80% of the floor is dead, Clean Sweep's rest. Surveyor's Map puts the stairs on it from the first second.
- **It marks every drop of Legendary rarity or above lying on the floor, gear and gems alike**, as a diamond in its rarity's colour, the rarest drawn on top. The owner, 2026-12-02: "It would be nice if legendary and above items shows on the overlay map", and 2026-12-03: "Mark all legendary and higher on the overlay map. Not just anything your filter doesn't hide." The loot filter is not asked. A drop is marked only once its cell has been seen, and one beyond the map's edge is marked on the edge, in its direction, as the stairs are; both are judgements. Crafting materials and gold have no rarity and are never marked. Issue #3031.
- **It is centred on the player at a fixed scale**, the owner's choice of 2026-11-21 ("Centred on you"): a square seven tenths of the screen's shorter side, 24 pixels a cell on a screen 1080 pixels high (about 31 cells across), scaled with the screen's height. Parts of a large floor lie off its edge.
- **Its floor is drawn at 40% opacity**, inside the 30 to 50% that players report choosing in Path of Exile, so the game shows through.
- **It is not drawn while a full screen is open**: the inventory, the character sheet, the passive tree, the skill choice screen or one of the empire's screens.
- **Up on the map is up on the screen.** The camera looks along the world's +X, so the map does too.

  

**What the genre settles, and what it does not.** That such a map is drawn over play, keeps the game running, shows where the player has been and marks the stairs: Diablo II's own controls page. That it is see-through with an opacity players choose: Diablo II: Resurrected's settings and Path of Exile and Last Epoch players' posts. Diablo IV has no such map, by choice. **The 3 cell reveal, the square of seven tenths, 24 pixels a cell and the 40% opacity are judgements.** `docs/DECISIONS.md` records the sources.

  

## **Over the World, Not on the Frame**

Two things are drawn in the world rather than on the heads-up display, and they
are listed apart from it because they are not part of it. Whether a lethality
mode hides them is a separate question from whether it hides the display above,
and it has not been answered.

  

**A floating number where every blow lands.** It says how much reached health,
and how much an energy shield or a mana pool took, health first. A blow that was
evaded says so in a word, and one that armour and resistance stopped completely
shows a zero, because a defence working is as much worth seeing as a defence
failing. Colour says where the damage went and the text says which outcome it
was, so neither is the only channel. A damage over time tick is drawn smaller
than a blow.

**A critical strike is drawn in its own colour, and larger.** Amber orange, and
not red, because red belongs to the attack telegraph. Only a critical strike that
got through is drawn that way: one an evasion, a block or the defences stopped
says what it says in the ordinary colours, because a hit that did nothing is not
made interesting by having been a critical strike.

**That is the one place colour says something other than where the damage went**,
and it is a deliberate exception rather than the rule loosening. For a critical
strike, colour no longer separates a hit that reached health from one an energy
shield absorbed; the two figures in the text still separate them. The exception
was made after playing a build that marked a critical strike by size alone, in
which a critical strike could not be told from an ordinary hit.

  

**Path of Exile 1 and 2 ship no floating damage numbers at all**, and are the
only games in the genre that do not. Diablo 4 and Last Epoch both ship them with
a switch, and this follows those two, because this game settles its combat
constants by playing them and that cannot be done while the figures are
invisible.

  

**A health bar over a creature, once it has been hurt.** Nothing is drawn over a
creature at full health, over a dead one, or over the player's own character,
whose health is on the frame instead. **A creature the player commands, a thrall
or a summoned minion, has its bar filled green, `#3FA34D`**, so the player can
see which are theirs; every other creature's is the health red. The owner ruled
it for a thrall on 2026-09-13, and it was extended to every follower on
2026-10-02. **A creature commanded through one of the player's own is green
too**, such as the Imps a taken Gatekeeper calls, which follow the Gatekeeper;
and so are those Imps once the Gatekeeper is gone, because they stay on the
player's side (issue #2867). A creature anybody else commands stays red. **Path of Exile does the same** even when
its own "Show Mini Life Bars on Enemies" setting is switched on: a bar appears
after an enemy has been damaged or moused over, and not before. Diablo 4 makes
showing one always a state the player has to choose rather than the only
behaviour. The reason to follow them is the art direction stated in the Audio
section: the world is deliberately dark and low-light, and a bar over every
creature standing in it undoes that before a fight has started. `DECISIONS.md`
carries the sources.

  

**Neither may wear the telegraph's `#FF3020`.** There is one telegraph colour for
the whole game and it has to mean "this ground is about to hurt" in every
environment, so nothing else may claim it. Every bar carries the same near-black
backing the telegraph's outermost ring uses, for the same reason that ring
exists: it makes contrast a property of the bar rather than of whatever it
happens to be standing against.

  

## **Accessibility**

**What accessibility means here, and what it does not.** It means removing barriers that make the game impossible to play for some people: perception, language, and physical safety. It does not mean removing difficulty, and it does not guarantee any particular interface element.

  

A mode that hides the heads-up display is a difficulty choice the player opts into. It is not an accessibility failure, and Hardcore and Heretic hiding it is not in conflict with anything below. Where a mode hides the display, the options below apply to whatever remains visible.

  - Multiple language support
  - Colorblind-friendly palette options
  - Scalable HUD elements (text size, cursor size)
  - Reduced ability VFX opacity option
  - Epilepsy-safe mode (reduces flashing effects)

  

## **Visual Identity per Cataclysm**

Each of the eight Cataclysms has a colour and material theme. **The environment
follows the theme directly** — a Demonic dungeon is lava, fire and smoke — so the
art direction for a Cataclysm falls out of its theme rather than being designed
separately.

**Creatures and objects are dark, worn and realistic, in the direction of Path of
Exile 2 and Diablo IV**: broken outlines, wet or dusty surfaces, and few bright
points, which mark what the player must see (eyes, mouth, weapon). A creature is
never made simpler or more like a cartoon because that is easier to build.

  

| Cataclysm | Theme | The environment is |
| :-- | :-- | :-- |
| Demonic | Red, fire, lava | Lava, fire, smoke. Two of three dungeons are open land of volcanic rock under ash with lava in its dips; one of three is walled |
| War | Grey, steel, pride | Steel, banners, fortification |
| Death | Black, shadows | Shadow, bone, cold |
| Famine | Brown, dying | Withered, cracked, drained |
| Void | Black and purple, nothingness, eldritch horror | Absence, erasure, warped space, and living flesh in the stone: tentacles, many eyes, many teeth |
| Celestial | Gold and white, holy | Light, gilding, ward |
| Pestilence | Putrid green and brown, rot | Rot, spores, wet decay |
| Chaos | Black and white, no hue at all | Unstable, streaking, never settling. See below |

  

### **The telegraph is one colour everywhere, and it is not the Cataclysm's**

**What makes an attack warning visible is its shape and its edge, not its
colour.** A telegraph is a hard-edged geometric shape — a circle, a cone, a line,
a ring — with a fill that sweeps as the wind-up runs out. Nothing in an
environment has that shape or that motion, which is what lets it be seen against
lava, against shadow, or against a crowd of twenty enemies.

  

**There is one telegraph colour for the whole game.** It does not vary by
Cataclysm, by damage type, or by enemy. The creature's own art and its
Cataclysm's environment already say what is attacking; the warning shape only has
to say *where* and *when*, and it has to do that everywhere.

  

**It is four concentric bands: three opaque rings around a see-through middle.**
Outermost first, with the widths in centimetres:

  

| Band | Width | Value | What it is for |
| :-- | :-: | :-- | :-- |
| Outer ring | 6 | **`#0A0F12`** | Near-black. Carries Celestial and Chaos, where everything else is brighter than the ground. |
| Bright ring | 8 | **`#FF3020`** | Red. Carries the dark environments, and is the colour the marker reads as. |
| Inner line | 4 | **`#FFD9CF`** | Warm near-white. Carries War's mid grey and Demonic's lava, where the other two are close to the ground's own brightness. |
| Fill | — | **`#FF3020` at 35% opacity** | Covers exactly the ground that hurts. Tints it rather than covering it. |

  

**Three rings rather than one, because no single colour survives every
environment.** Death and Void are built on black, Celestial is gold and white,
and War's steel sits in the middle where both a bright colour and a near-black
one are close to the ground. Which ring does the work changes with the ground,
and at least one is always in strong contrast.

  

Measured against the extreme of each of the eight themes, the weakest case is
**3.92:1** against Demonic lava, and every other environment is better. Three to
one is the accessibility threshold for a graphical object that is not text.

  

**The inner line is what makes the red work.** Without it the worst case is
2.47:1, which fails. The red ring and the near-black ring are both close to War's
mid grey, and adding a light band gives that environment something to contrast
against. It is also why the red is more readable than the cyan it replaced, whose
two-band worst case was 3.22:1.

  

**The fill carries none of the readability, and that is why it can be
see-through.** A translucent band's contrast against the ground beneath it falls
toward 1:1 as it fades — at 25% over War's steel grey it is 1.54:1 — so it could
never have been the thing the guarantee rested on. At 35% the marked ground is
tinted and the floor still reads through it.

  

**Red because it is the genre's colour for danger.** Shipped action role-playing
games use red or orange for an incoming attack, and a cool colour does not read
as threatening. The cost is real and is accepted: red is at its weakest against
Demonic lava, which is the one environment this project has any art direction
for, and the inner line is what keeps it above the threshold there.

  

**The exact value is a judgement rather than a derivation.** It was chosen by
looking at it in the sandbox, which is what the console variables under Live
Tuning exist for.

  

A telegraph is drawn with an **unlit, emissive** material, so its brightness is
fixed by its own material rather than by whatever light the room happens to have.
This is what makes the measured contrasts above hold in play rather than only on
paper.

  

### **The effect palette, which is not the environment palette**

The table above says what a **place** looks like. This one says what a **skill's
effect** looks like, and they are deliberately different.

  

**Every damage type gets two colours.** The primary is the hue the effect reads
as. The secondary is a dark anchor in the same family, and it is not decoration —
it is what keeps the effect legible when the primary matches the floor it is
standing on.

  

| Damage type | Primary | Secondary | Reads as |
| :-- | :-- | :-- | :-- |
| Demonic | `#FF7A2E` | `#3A0A02` | Fire and lava |
| Death | `#8FD8EC` | `#0C1418` | Icy blue, cold, bone |
| War | `#9AA7B4` | `#1C2229` | Gunmetal and steel |
| Famine | `#BCA95F` | `#221A0E` | Dying leaves, drained |
| Pestilence | `#B4E84A` | `#16200A` | Toxic, putrid, acid |
| Void | `#B978F5` | `#140A20` | Erasure |
| Celestial | `#FFE9A8` | `#3A2A08` | Light and gilding |
| Chaos | `#D6D6D6` | `#232323` | No hue at all |

  

### **The one rule that generates the rest**

**A world surface may not exceed 30% brightness. An effect's primary may not fall
below 60%.** Those two numbers are the whole readability guarantee, and they
replace checking eight colours against eight environments one pair at a time.

  

The arithmetic: to reach the 3:1 accessibility threshold for a graphical object
that is not text, against the brightest surface the world is allowed to have, a
colour has to reach **60.5%** brightness. Every primary above does. The darkest is
Void at 61.9%.

  

**This is why the environment cap is load-bearing rather than a style
preference.** If a floor is ever built brighter than 30%, it does not look
slightly wrong — it silently breaks the readability of every effect in the game,
and nothing would report it.

  

### **These are base values, not the finished look**

**A flat swatch of one of these colours is not what the game will look like, and
judging the palette from one is misleading.** The project owner said so directly
on 2026-08-13: "there's just something wrong with looking at a flat color and
trying to envision it as part of a video game. Needs a material and texture and
all that."

  

That is correct, and it is the same objection that produced the attack warning
marker's rework. What the table above fixes is the **starting constraint** — the
hue an effect reads as, and the guarantee that it stays visible. The finished
appearance comes from the material on top of it: how far the emissive pushes past
the base value, how the surface moves, how dense it is, and how fast.

  

### **The item rarity ramp**

Item rarity is shown through colour, frame and drop effect, and never through the
model. The Item Rarities section states that rule and why.

**The eight rarity colours, in tier order:**

| Rarity | Colour | sRGB |
| :-- | :-- | :-- |
| Everyday | Grey | `#9D9D9D` |
| Quality | White | `#FFFFFF` |
| Superb | Green | `#1EFF00` |
| Masterful | Blue | `#2E9BFF` |
| Legendary | Yellow | `#FFD100` |
| Mythical | Orange | `#FF8000` |
| Ascendant | Purple | `#A335EE` |
| Cataclysmic | Red | `#FF4040` |

### **The crafting material ladder**

**Crafting materials get their own five colours, in one hue family, so a
material's name is never mistaken for gear's.** Both lie on the same dungeon
floor and both are read as a name, so the eight rarity colours above could not be
borrowed for the five material tiers without putting a Rare material and a
Masterful sword on screen in the same blue.

| Tier | Name | sRGB |
| :-- | :-- | :-- |
| 1 | Common | `#2E9E8E` |
| 2 | Uncommon | `#23BFAB` |
| 3 | Rare | `#16DCC4` |
| 4 | Very Rare | `#4EF0DC` |
| 5 | Extremely Rare | `#B6FFF4` |

**All five are cyan, which the gear ramp does not use.** The nearest gear hue to
any of them is Masterful blue, 36 degrees away. The category is readable before
the tier is, which is what Path of Exile does by drawing every currency item in
one tan whatever it is worth.

**They brighten at every rung**, from a relative luminance of 0.27 to 0.88, so the
ladder is readable with no colour vision at all — the same reason the gear names
carry a border thickness.

**A material's name carries a border too, one pixel a tier**, from one for Common
to five for Extremely Rare. That is the same rule the gear names follow and it
answers the same requirement.



**The values live in the Colour column of the Material Tiers sheet in
`docs/All_Things_Cataclysm.xlsx`**, stated as sRGB and converted to linear when
`game/Data/MaterialTiers.csv` is generated, exactly as the gear rarity colours
are.



**The values live in the Colour column of the Gear Rarity sheet in `docs/All_Things_Cataclysm.xlsx`**, stated as the sRGB a colour picker shows and converted to linear when `game/Data/GearRarity.csv` is generated, the same way the damage-type colours are. They are close to the item quality colours the genre has used for twenty years, brightened where a value would be dim against a dark dungeon floor: the blue is lightened from the usual `#0070DD` and the red from a darker one that would read as a damage effect.

  

**The first two rungs were the other way round until 2026-08-19, and were swapped to match the genre.** Everyday was white and Quality grey, which is backwards from what every game of this kind does: there grey means worthless and white means ordinary, so a player arriving from one of them read the grey name as the poorer of the two when it was the better. The project owner had both colours on screen after loot drops were built and decided to flip them. Issue #711.

  

**These deliberately overlap the damage-type palette above, and that is not a
problem.** Seven of the eight sit close to one of the eight Cataclysm hues — grey
against Chaos, green against Pestilence, blue against Death, yellow against
Celestial, purple against Void, red against Demonic, orange against Demonic
again. **The two palettes never share a surface.** Rarity colours appear on item
names, inventory frames and the marker over a drop on the ground. Damage-type
hues appear on skill and damage effects. Nothing is both an item and an attack,
so nothing has to be told apart from itself. Path of Exile and Diablo both run a
rarity ramp and an elemental palette at the same time for the same reason.

**Colour is still not the only channel**, for the same reason the effect palette
carries a second one. A player who cannot separate two hues has to be able to
separate two rarities, so the frame and the drop marker must differ by shape or
motion as well as by colour. The Accessibility section is what this answers to.

**On the inventory grid the frame and the ground carry that colour, dulled, and no text does.** Every piece of
text on that screen is drawn in one ink: letters in the item's colour put one of the thirteen rungs, Ascendant
purple, at 3.95:1 against the panel, under the 4.5:1 an ordinary line of text has to reach (2026-08-19, issue #734).
Since 2026-12-31 the frame is one line of about 60 per cent of the colour's brightness round a tint of dark stone, after the
owner found the first drawing "a bit too... bright and shiny/cartoony". **The hue is the same as on the floor.** The frame's
thickness no longer rises with the rarity there; the tooltip names the rarity in words instead.
`Inventory_Screen_Design.md`, "Dark, worn and dull", has the limits.

  

**The second channel is a border around the name, and its thickness is the rarity.** A drop's name on the dungeon floor is drawn inside a rectangular outline one pixel thick for Everyday and rising by one pixel a rung, so Cataclysmic sits inside eight. Thickness is readable without any colour vision at all, it needs no art asset, and it is what Path of Exile's item filters already give a ground label: their five axes are text colour, **border colour**, background colour, font size and a beam of light. Decided by the project owner on 2026-08-19. Issue #718.

  

**Thickness rather than size or motion**, both of which were considered. Font size is arguably neither shape nor motion, so it would not satisfy the sentence above as written. Motion would satisfy it and costs a tick on an actor that deliberately has none, and a moving name is harder to click than a still one.

  

**A piece of gear has its name drawn only within ten metres of the character, and a name that is not drawn cannot be clicked.** Ten metres sits between the three metres a click can reach from and the fifteen metres a crafting material comes from on its own, so a player reads a name, decides, and walks to it. Past ten metres there is no name and therefore no click target at all, which ends the walk-and-collect that a click from across a room used to start; that is what Path of Exile and Last Epoch do, where a ground label is only drawn within a radius of the character and a label you cannot see is a label you cannot click. Decided by the project owner on 2026-08-31 after a play session where the names covered the screen. Issue #1116.

  

**A crafting material has its name drawn at any distance, and that exemption is forced rather than chosen.** Ten metres is shorter than the fifteen metres at which a material is collected without being clicked, and that collection is checked every frame, so a material is only ever still lying on the floor when it is already too far away to be named. The two windows do not overlap at all, and the effect of applying the rule to materials was that a material's name was never drawn in play. Exempting them means a player sees a material named across the room, and sees the name wink out as they walk into the fifteen metres and it comes to them; that is the whole of the feedback that a kill produced materials. It is the mirror of the rule that gear is never collected automatically: the two kinds of drop are collected differently, so they are shown differently. Decided by the project owner on 2026-09-01. Issue #1117.

**The loot filter decides which drops are named, and how.** A filter is a list of rules, highest first. Each rule matches on any of: rarity; the kind of drop or a gear slot; gear level (+0 to +10); specific affixes, with a minimum tier and a minimum count; having an enchantment; socket count; a weapon damage type; a material's tier; a gem's rarity; rarity at least N rungs below the current difficulty tier's rarity; and rarity below what is worn in the same slot. Every condition in a rule must hold, and the highest rule that matches decides. A rule shows the drop, hides it, or restyles its name's text colour, background colour and size (1, 1.25 or 1.5 times), from a palette of the eight rarity colours and four more. **The border is never restyled: it stays the rarity marker.** There is no sound and no beam, because the project has neither. A filter holds at most 75 rules. Decided by the project owner on 2026-11-22, issue #2846; `DECISIONS.md` carries the sources and the rulings.

**A hidden drop stays on the floor. Holding Left Alt shows it, faintly, and while shown it can be clicked.** That is Path of Exile's behaviour. A crafting material, gold and gems are never hidden, because they are collected within fifteen metres whether named or not; they can be restyled.

**A new player's filter is "Hide worse than worn": it hides a piece of gear whose rarity is strictly below the rarity worn in the slot it would fill.** The owner, 2026-11-22: "What if we hid everything that was below the tier of the currently equipped slot? So for instance, if you had a superb helm, it would hide trash and quality helms. Rings would be the only exception as it would have to be based off your lowest ring tier." Rings compare with the lowest ring worn, and weapons with the lower of the two hands; one two-handed weapon decides alone. A slot with nothing worn in it hides nothing, and for rings or weapons one empty slot is enough. The rule reads what is worn now, so changing gear changes what is hidden at once. The other two built-in filters are "Everything", which hides nothing, and "Strict", which also hides every Everyday and Quality piece.

**Auto-Loot, a keystone of the empire tree, takes the gear the filter hides as it drops.** The player picks one of two, and can change it between dungeons: **Auto-Seller** sells each such piece for 25% of what the merchant pays for it, at least 1 gold; **Auto-Shatter** dismantles it, with the materials and the learning of a dismantle at the forge, at the magic find the piece dropped with. A piece it takes never reaches the floor, so Left Alt does not show it. What a Corrupted Stalker wore is taken as any drop is; **an infested piece is left**, because taking one is the player's own choice of risk. Without a choice made it does nothing. A line above the skill bar counts what was taken. Built 2026-12-30, issue #2846.

**L opens the loot filter screen.** It lists the filters, the built-in three first; the picked filter's rules; and an editor for the picked rule, where each condition and the action is a button that toggles, cycles or steps. The player makes a filter the one in use, makes a new empty one, copies any filter, renames or deletes one of their own, and adds, removes, moves and edits rules. A player keeps at most ten filters of their own. **The built-in filters can be used and copied but never changed, renamed or deleted, and no filter of the player's can take a built-in's name.** The filters and the choice of the one in use are kept in a file of their own on this machine, outside the save records, so every character on the machine shares them. Decided by the project owner on 2026-11-22, issue #2846.

  

`Niagara_Conventions.md` in this folder carries those as separate per-damage-type
values alongside the two colours, exactly so the colour is one axis of five rather
than the whole identity:

  

| Value | What it varies |
| :-- | :-- |
| `EmissiveMultiplier` | how far above the base value the effect glows |
| `SpawnRateScale` | denser for Pestilence, sparser for Void |
| `VelocityScale` | fast for War, slow-drifting for Famine |
| `MotionCurve` | the damage type's characteristic movement |

  

**So the palette cannot be signed off from a swatch and is not being asked to
be.** It becomes judgeable when the first effect exists in the sandbox, which is
step 4 of the build order in `Niagara_Conventions.md`. Expect to adjust these
values then; the two brightness numbers are what must not move.

  

### **Two of these are deliberately not what they were asked for**

**Void was asked for as "darker purple" and is not dark.** A dark effect on a
dark floor cannot be seen, and Void's own environment is the darkest of the eight.
Its darkness lives in its secondary and in its **form** — erasure, pulling inward,
a centre darker than the floor — rather than in its primary. This is the same
conclusion the attack warning marker reached: what reads as absence is a bright
rim around a dark centre, not a dark shape.

  

**War was asked for as "basic looking" and is gunmetal rather than white.** A
neutral white steel measured as confusable with Chaos, which is defined as having
no hue at all. Gunmetal keeps War reading as armour rather than as an element,
and separates the two. Blood red stays as War's accent for bleeding effects
specifically; it is not the damage type's colour.

  

### **Where hue cannot separate a pair, form does**

Three damage types are built on darkness and two share brown, so some pairs are
separated by shape and motion rather than by colour:

  

  - **Death settles downward.** Bone, frost, things falling still.
  - **Void pulls inward.** Erasure, geometry warping toward a point.
  - **Chaos never settles.** It is the only one with no hue, and it is the only
    one whose surface is always moving.
  - **Famine drains and drifts.** Slow, desaturating, falling apart.
  - **Pestilence spreads and clings.** Fast, dense, wet.

  

A shape and motion difference survives twenty enemies attacking at once. A subtle
hue difference does not.

  

### **What Chaos looks like**

Chaos is the hardest of the eight to state, because "black and white, random" is
a description of a feeling rather than of a surface. The buildable version:

  

**Light moves across the surface and the amount of light on screen does not
change.** Chaos is the only damage type with no hue at all, and that absence is
what identifies it — not brightness swinging up and down.

  

**The randomness is in the roll, not in the animation.** Each Chaos effect gets
one instability value when it is cast. A single instance looks stable for as long
as it exists; two instances look different from each other. That one value drives
how fast the surface moves, how far apart its lightest and darkest points are,
how far the geometry displaces, and how dense the streaking is. A low roll reads
calm and grey, a high roll reads violent, and **the player can see which they got
before the damage lands** — which is worth having, because section IV gives Chaos
the widest damage range in the game.

  

Risk of Rain 2's Void Fiend is the shipped precedent: one Corruption gauge from 0
to 100% swaps its abilities at the ends, and the character's shake amplitude
scales continuously with the gauge, so the number is readable as motion before it
matters mechanically.

  

**The streaking is made by moving textures against each other, not by switching
between states.** Two greyscale samples multiplied together at mismatched tiling
rates and mismatched scroll speeds, read through a gradient whose position is
driven by elapsed time. That is Destiny 2's method, described by one of its
senior visual effects artists, and its point is that nothing pops — the surface
is always moving and never steps.

  

### **Three rules that keep Chaos safe, and one that is not about flashing**

This document commits to an epilepsy-safe mode. Chaos is the theme that mode
exists for, and the rules below are what let it be built at all rather than
softened afterwards.

  

  - **Never a full black-to-white swap.** Run the light and dark ends of the
    ramp between roughly 8% and 85% brightness rather than 0% and 100%. A true
    black-to-white change is the largest possible, and about ten times the
    published general-flash threshold.
  - **Keep the alternation slow.** Any one point on the surface should cross
    from light to dark fewer than twice a second. The published limit is three
    general flashes per second.
  - **Displace geometry, do not spawn and remove it.** A particle appearing or
    disappearing is a step change in brightness. Moving vertices is not.

  

**The fourth rule is the one that is easy to miss, because it has nothing to do
with flashing.** Xbox's accessibility guidance fails alternating high-contrast
bands with **no flashing at all**, when the contrast difference is more than 10%
and the pattern covers about a fifth of the screen or more. **Black and white
streaking across a floor is exactly that pattern.** So Chaos streaks must be
irregular in spacing and direction and must never settle into parallel bands.

  

**The epilepsy-safe mode clamps Chaos rather than disabling it**: it caps the
instability value, reduces the distance between the ramp's ends, halves the
movement speed, and turns off geometry displacement. A Chaos dungeon still looks
like Chaos.

  

### **One thing this leaves open**

  - **How Death and Void environments are told apart**, given both are darkness,
    and how Famine and Pestilence are told apart, given both are brown. This is an
    environment and enemy question. It does not affect telegraphs.

  

## **Audio**

**Audio is part of the readability system, not decoration.** Two things in this
design make that literal rather than a general sentiment about immersion.

  

**The art direction fights the combat design.** The world is deliberately dark and
low-light, and the combat requires players to read and dodge telegraphed attacks.
An attack that is off-screen, behind the character, or lost in a crowd of twenty
Imps is not readable by sight. Audio is the channel that still works.

  

**Two of the three lethality modes hide the interface.** Hardcore shows the map
overlay only and Heretic hides the heads-up display entirely. A Heretic player has
no health bar, so **the low-health warning is the only channel telling them they
are about to die**. That is not an accessibility concession; it is the mode
working as designed, and it only works if the audio exists.

  

The reduced ability effect opacity option above has the same consequence. A player
who turns it on has deliberately weakened the visual channel and is relying on
this one.

  

### **The telegraph rule**

**An audio telegraph carries the same information as its visual telegraph, in the
same window, and never more.** It begins when the marker appears and ends when the
marker ends.

  

That follows from the wind-up cap in section X, which limits an enemy's wind-up to
half its attack interval. **The audio cue lives inside the same cap.** A cue that
fires late is worse than no cue, because it teaches the player to trust a signal
that does not give them time to act.

  

An audio telegraph never announces something the marker does not. If a player can
hear an attack coming that they could not have seen coming, the two channels
disagree and the visual one becomes the unreliable half.

  

**Positional, always.** A telegraph is placed in the world at its source, so
direction and distance are audible. This is what makes the off-screen case work,
and it is the reason telegraphs are not played as flat interface sounds.

  

### **Per-damage-type identity**

Each of the eight damage types has its own audio identity, matching the visual
identity in the style guide, so a player can name what hit them without seeing it.
The thematic anchors are the ones the Tags sheet already gives — Demonic is fire,
lava and rage; Void is abyss, gravity and erasure.

  

**The identity lives in timbre, not in pitch or volume.** Pitch and volume are
already spoken for: pitch carries enemy size and volume carries distance. A damage
type that announced itself by being louder would be indistinguishable from one
that is closer.

  

### **Combat audio, in priority order**

When several of these want to be heard at once, the earlier one wins. The order is
the design, not a mixing convenience.

  

| Priority | Cue | Why it is where it is |
| :-: | :-- | :-- |
| 1 | Enemy attack telegraph | The only one the player can still act on |
| 2 | Low health | In Heretic it is the only warning that exists |
| 3 | Damage taken | Confirms the thing that just went wrong |
| 4 | Hit confirmation | Confirms the thing that went right |
| 5 | Class resource full or spent | A build decision, not a survival one |
| 6 | Everything else | Ambience, footsteps, loot |

  

**A telegraph ducks everything below it.** In a fight against twenty Imps the
telegraph is the sound that must survive, and the crowd is what would otherwise
bury it.

  

### **Empire layer audio**

The empire runs on a day clock, and its events are the ones a player can miss by
looking at the wrong part of the screen. These interrupt rather than blend.

  

  - **Surge warning** — the strategy layer's equivalent of a telegraph. It has to
    arrive with enough time to act, on the same principle as a combat wind-up.
  - **A city falling** — a permanent loss inside the run. It is heard once and it
    is unmistakable.
  - **A dungeon resolving** — the timer the player has been spending days on
    completing.

  

### **Music**

Three states, following where the player is rather than what they are doing.

  

| Where | Direction |
| :-- | :-- |
| The capital | The only place that is not under threat. Sparse and low, but not dread — this is where the player plans |
| The empire map | Time passing and pressure building. Tied to the day clock, so it tightens as a surge approaches |
| A dungeon | Dread, and it gets worse with depth. A floor costs a day until a player has invested in lowering that rate, so early on descending and running out of time are the same movement |

  

**Music yields to combat audio.** It is the first thing ducked and the last thing
restored, because nothing in it is load-bearing.

  

### **Voice**

**Enemy vocalisations only. No dialogue, and no narration.** The design has no
dialogue system and no branching conversation anywhere, so there is nothing for
voice acting to attach to.

  

Enemy vocalisation is not flavour here: a creature's voice is part of its
telegraph, and it is the part that works when the creature is off-screen. The
seven Demonic enemies each need one, and the Paragon packs the vertical slice is
cast from ship them.

  

**This keeps localisation cheap.** Section XIII commits to multiple language
support, and a game with no spoken dialogue localises as text alone.

  

The implementation plan — middleware, naming conventions, mixing buses, and how a
telegraph cue is authored alongside its animation — is in `Audio_Design_Plan.md`
in this folder.

  

# **XIV. Monetization**

## **Base Game**

**Cataclysm is bought once and owned.** It is sold at Early Access for $25 to $30.
There is no free client, no subscription, and no trial.

  

**Buying the game buys all of it.** All 8 Cataclysms, all 24 classes, empire
management, city upgrades, the capital hub, all crafting systems and all weapon
types are included in the purchase. There are no paywalls on gameplay content, no
pay-to-win mechanics, no stash or storage fees of any kind, and no character
slots for sale. An account's 24 slots are the whole allowance and nothing raises
them; the only way to free one is to delete a character.

  

**Why bought rather than free.** A free client earns nothing until a cosmetics
shop exists, and a cosmetics shop earns nothing without a very large returning
audience. Path of Exile sustains that model at roughly 100,000 concurrent players
at a league launch, with thirteen years of league cadence behind it. This game has
no route to that audience before it has been played, and the free-to-play plan
would have built the most server-expensive configuration in the genre and taken
payment last. `DECISIONS.md` records the reasoning and its sources.

  

**Nothing about this reduces what a player gets.** The two things free-to-play
games normally sell alongside cosmetics — stash space and anything affecting
gameplay — were already ruled out above and stay ruled out.

  

## **Seasonal / League Updates (Free)**

**Seasons are free content patches that are added permanently to the game, and
they work offline.** A season is not a server-side ladder that the game needs a
connection to reach. An online ladder runs alongside it for online characters,
and it is optional.

  

That follows from the offline commitment in section VIII: offline play covers the
whole game rather than parts of it, so a season that existed only online would
make offline a second-class version of the game.

  

  - New temporary league mechanic resetting or changing the core loop for 3-4 months.
  - A few new powerful non-set unique items or generic enchantments.
  - Class/skill rebalances and QoL improvements.
  - Permanently added to the game when the season ends, rather than removed.

  

## **Cataclysm Expansions (Paid, $10-$20)**

Each expansion adds a permanent new Cataclysm to the game. The base game remains fully playable without expansions — expansions layer new content on top of what already exists rather than replacing or gating it.

  - New Cataclysm with unique world mechanic.
  - New enemy types, dungeon modifiers, and zones.
  - 3-4 new build-defining enchantment sets.
  - New permanent progression content tied to the expansion's theme.
  - Released every 6-12 months, timed with a new season launch.

## **Cosmetics**

**Cosmetics are a supplement to the purchase price, not the thing that funds the
game.** The game is paid for when it is bought and again at each expansion. A
cosmetics shop is optional revenue on top, and the game has to be viable without
it.

  

That is the practical difference the business model makes here: under the previous
free-to-play plan the shop was the only revenue outside expansions, which made it
a launch requirement. It is now a Phase 3 item that can stay in Phase 3.

  

Nothing in the cosmetics shop affects gameplay in any way.

  - Armor and weapon skins
  - Skill visual effects
  - Capital and city skins
  - Empire map themes
  - Pets and companions
  - Back attachments and character effects

All cosmetics are purely visual — no pay-to-win, ever.

# **XV. Development Roadmap**

**Two of the five milestones this project tracks work against were not defined
here until 2026-09-12.** Phase 1, Phase 2 and Phase 3 were. "Phase 0 —
Foundations" and "Design Documentation" existed only as one-line descriptions on
GitHub, with no definition in this document or in `docs/DECISIONS.md`, while 47
and 133 issues respectively were closed against them. The two below were written
from that closed work rather than from an intent nobody had recorded, and they
are here so that the next person sorting an issue has something to read.

## **Phase 0 — Foundations**

**Everything that must exist before a game feature can be built, and everything
that produces, checks or drives the game rather than being part of it.**

  - The engine project and its core systems, brought into existence — the Unreal
    project itself, the Gameplay Ability System, the attribute sets, the gameplay
    tag table, the input scheme, the animation pipeline.
  - The machinery around the game: the pipeline that turns the design workbook
    into what the engine reads, the build and test wrappers, the test
    infrastructure, continuous integration, and the project's own instructions.
  - The headless simulation in `sim/` and the analysis scripts that derive
    numbers from it, which are a tool for answering design questions rather than
    part of the shipped game.
  - Third-party content: acquiring the art packs, deciding how they are stored,
    and keeping the editor's configuration from fighting the repository.

**How to recognise one: if fixing it changes what happens in play, it is not
Phase 0.**

## **Design Documentation**

**Work whose deliverable is the design record itself** — this document, the
design workbook `docs/All_Things_Cataclysm.xlsx`, the gameplay tag vocabulary, or
the passive tree definitions.

  - **A gap.** The design does not say something it needs to say: a number never
    set, a system described but never specified, an entity that exists in one
    place and not another.
  - **A contradiction.** Two parts of the design record disagree, or the design
    record disagrees with the workbook, the tag vocabulary or the simulation.
  - **Designing new content.** Writing the skills, a passive tree, or an enemy's
    abilities, where what is produced is design rather than code.

**It is decided by the deliverable and not by which phase consumes it.** Designing
the vertical slice's Demonic skills is Design Documentation even though the slice
is Phase 1, because what is produced is a design.

**It is not a phase.** It sits in this list beside four things that are
sequential stages, and it is not one: work has been closed against it throughout,
alongside Phase 0 and Phase 1 both.

## **Phase 1 — Vertical Slice**

  - Implement one full Cataclysm (Demonic) with 5-7 enemy types and a complete boss.
  - Build and validate the core combat loop with one weapon type and one damage type.
  - Implement the basic empire map with Surge mechanics and city loss.
  - Implement the passive class tree system with one fully designed tree (Demonic / Masochist).
  - Implement the skill system with Demonic skills across 3 weapon types.

  

## **Phase 2 — Early Access Launch**

  - All 8 Cataclysms implemented with unique quest mechanics.
  - All 24 classes with complete passive trees.
  - Full skill matrix for all weapon types and at least 4 damage types.
  - Complete itemization system including enchantments, gems, and the Cataclysmic Forge.
  - Multiplayer co-op support.

  

## **Phase 3 — Full Release**

  - Complete skill matrices for all damage types.
  - All empire upgrade content.
  - Seasonal league infrastructure.
  - Full cosmetic system.
  - Platform ports as applicable.

  

# **XVI. Risks and Mitigations**

| Risk | Mitigation |
| :-: | :-: |
| Skill matrix scope creep (11 weapons × 8 damage types × 6 non-basic slots = 528+ skills) | Launch with one complete damage type per patch. Use tag-based design to maximize re-use and make each skill feel distinct. |
| Time pressure mechanics frustrating casual players | The lethality mode (Standard, Hardcore or Heretic) lets players tune the urgency, and Standard is the default. Permanent meta-progression ensures no run feels wasted. |
| Passive tree complexity overwhelming new players | Strong visual design with clear branching and class fantasy. Beginner preset builds. In-game tooltips on all node interactions. |
| Enchantment system creating too much variance in loot quality | Weight system ensures common drops are consistently useful. Weight-1 enchantments are rare enough that they feel like jackpots, not baseline expectations. |
| Multiplayer balance (empire shared vs. individual) | Design empire as shared resource in co-op with individual character builds. Extensive playtesting during Early Access. |

  

# **XVII. Conclusion**

Cataclysm is designed to be a relentlessly engaging ARPG that respects player time and rewards deep knowledge of its systems. The fusion of dungeon crawling, empire management, and roguelike meta-progression creates a game that is immediately accessible at the surface but deeply strategic underneath.

  

The core promise is simple: every decision matters, every run teaches something, and every build feels distinct. The weapon-type-driven skill system, class passive trees, and tag-based enchantment system combine to create a build space large enough to sustain hundreds of hours of theorycrafting without ever feeling arbitrary.

  

The empire management layer ensures that even the time between dungeon runs is engaging and consequential, making Cataclysm more than just a dungeon crawler — it is a game about managing chaos under pressure, and the satisfaction of building something powerful enough to stand against the end of the world.

  