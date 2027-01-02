# Inventory and Gear Screen

How the carried inventory and the worn gear are laid out and operated. Written
for issue #854, after the project owner played on 2026-08-23 and reported that
the whole screen was bad and should follow what Path of Exile and Last Epoch do.

**This is the screen the game has since 2026-12-31** (issue #880). Until then it drew
48 identical cells beside a list of nineteen gear slots, and every piece took one cell.

## What was already decided, and by whom

**Items occupy different numbers of cells.** Decided by the project owner on
2026-08-23 in issue #855: "yes, build item footprints ... a two-handed weapon is
2 wide by 6 high, and the cells themselves get smaller." The same decision states
that this game follows Path of Exile here rather than Last Epoch, which
deliberately removed footprints, and that the choice was made knowingly.

**The project owner asked for it again on 2026-12-31**: "make items takes up a different
number of grids at some point. So like a 2h warhammer would take up 2x6 as would a chest
armor and a helm would be like a 2x2 and a ring would be 1x1 and a staff or a spear would
be 1x6 etc." A staff and a spear became 1 by 6 with it. A chest piece stays 2 by 3.

## What the genre does

| | Path of Exile | Last Epoch | Diablo IV |
| :-- | :-- | :-- | :-- |
| Carried grid | 12 wide by 5 high, 60 cells | A flat grid; an 8 by 12 storage space opens from the same window | 11 wide by 3 high, 33 cells |
| Item footprints | Yes. A ring is 1 by 1, a dagger or wand 1 by 3, larger pieces up to 8 cells | No | No. Every item takes one cell |
| Crafting materials | Share the bag and take grid space | A dedicated crafting material tab, separate from the bag | Separate tabs for consumables, quests and aspects |
| Gear slots | Arranged around a character figure | Arranged around a character figure | A character figure with the slots around it, 10 slots |
| Getting back to town | A portal scroll, usable almost anywhere | A portal, usable almost anywhere | A town portal on a short cooldown |

**The last row is why this game cannot copy any of their bag sizes.** Path of
Exile can afford a 60-cell bag because a player is a few seconds from a stash at
any moment. This game has no town portal at all: the Storage section of
`Cataclysm_GDD_v2.md` states that a player who fills up part way down a dungeon
cannot leave, and a dungeon runs 100 to 150 floors at one day each. A 60-cell bag
here would not be Path of Exile's pressure, it would be a much harsher one that
nobody chose.

**The argument for footprints is friction, and this game already has that
friction from somewhere else.** The general case for variable footprints is that
"the added friction of having to spend time sorting out your inventory to make
space for a few more items helps deter players from just picking up everything",
and that different sizes let a player recognise an item type without hovering.
The case against is that it "can become frustrating faster than the regular,
one-item-per-slot grid, when you spend hours upon hours playing and every 10
minutes you need to stop and clean it up." Both are real. This design takes the
first and manages the second by keeping the bag large enough that packing is
occasional rather than constant.

## The carried grid

**20 cells wide by 12 cells high, which is 240 cells.**

**Why 240 and not Path of Exile's 60.** The Storage section fixed the bag at 48
items and gave the reason: it "is not under pressure over ten floors, and it is
under real pressure over the 100 to 150 a Cataclysm dungeon spans." That is a
tuned figure. Footprints do not change how much a player should be able to carry,
they change how it is measured, so the cell count is chosen to hold the same 48
items rather than to match another game's screen.

The grid was sized when the game had 55 item bases, counting each base once:
their footprints averaged 4.24 cells, so 48 items needed 203 cells packed
perfectly, and about 239 with a seventh lost, because rectangles of mixed sizes do not
pack perfectly. **240 is that number.** Choosing 72 cells instead, which is the
smallest grid that holds a two-handed weapon, would hold about 14 items and would
cut the carrying capacity the design tuned by seventy per cent without anyone
deciding to.

**The grid holds the same 48 items with 130 bases, counted the way an item
drops.** Since 2026-12-30 the game has 130 item bases, 70 of them weapons, and
counting each base once no longer says what a bag holds. A drop picks its slot
first, a weapon then its weapon type, and only then the base, each an even pick;
and every base of a slot, and every base of a weapon type, has the same
footprint. So more bases do not change the mix of sizes a player picks up. The
average footprint of a drop is 3.48 cells, so 48 items need 167 cells packed
perfectly; at a realistic 85 per cent, 48 items need about 197. The 240 cells
hold that. (It was 3.55 before staffs and spears, the crossbows, the fist weapons
and the whips got the shapes of their pictures.)

**Why 12 rows.** A two-handed weapon is 6 cells high, so 6 is the floor. Twelve
means two of them stand in one column of the bag, and that the gear beside it can
hold a weapon's slot under three others.

### Where a piece goes

- **A new piece takes the first free place**, looked for column by column from the left and
  in each column from the top. Nothing is ever turned on its side: a sword that lies would
  need a second picture, and no game of the four that were looked at turns one.
- **"Is there room" is asked for a piece and not for the bag.** "No room in the bag for
  Greatsword." is what a refusal says, because a ring may still fit.
- **When gear is changed, the piece that goes on gives up its cells first**, and what comes off
  may use them. A full bag therefore never stops a sword from being changed for a sword. If a
  second weapon that comes off does not fit, nothing moves.
- **A bag saved without places is laid out largest first.** What does not fit stands in a row
  under the bag. It can be worn, sold, dropped, or lifted into the bag, and no gear is picked up
  while one stands there. Nothing is lost.

### The sort button

**One button, one order**: the largest first (height, then width), within a size by slot, then
the rarest first, then by name. If that order did not fit, nothing moves and the line above the
panel says so. Diablo IV has one such button as well; Last Epoch sorts and filters. A filter is
not made: the four colours and shapes in one bag are found by eye.

## Size on the screen

**A cell is 48 pixels at 1080 lines and never under 20.**

It was up to 112, which is what the play test called far too large. Path of Exile and Diablo IV
both sit near 48 pixels at 1080 lines, and a cell has to hold an icon rather than an image.

**The whole screen is one panel of 1650 by 778, made for 1920 by 1080**: the figure and the worn
gear on its left, the bag of 960 by 576 on its right. It grows and shrinks as one with the lines of
the monitor, so a monitor of 2560 by 1080 shows the same panel with more of the dungeon beside it, and
the interface size the player chose does not push it off the screen.

## What each item occupies

Width by height, in cells.

| Slot | Footprint | Cells |
| :-- | :-: | :-: |
| Ring | 1 by 1 | 1 |
| Necklace | 1 by 1 | 1 |
| Belt | 2 by 1 | 2 |
| Relic | 1 by 2 | 2 |
| Head | 2 by 2 | 4 |
| Shoulders | 2 by 2 | 4 |
| Gloves | 2 by 2 | 4 |
| Boots | 2 by 2 | 4 |
| Pants | 2 by 2 | 4 |
| Chest | 2 by 3 | 6 |
| Sword, dagger, axe, wand | 1 by 3 | 3 |
| Fist weapon | 2 by 2 | 4 |
| Whip | 2 by 2 | 4 |
| Crossbow | 2 by 3 | 6 |
| Shield | 2 by 3 | 6 |
| Staff, spear | 1 by 6 | 6 |
| Two-handed crossbow | 2 by 4 | 8 |
| Greatsword, greataxe, warhammer | 2 by 6 | 12 |
| Crafting material | 1 by 1 | 1 |

**A weapon has the shape of its finished picture**, ruled on 2026-12-31: a staff and a spear are one
narrow line, a crossbow and a shield are broad, a fist weapon and a rolled-up whip are square. Until
then every one-handed weapon but the shield was 1 by 3 and every two-handed one 2 by 6.

**A crafting material is one cell whatever the quantity**, in a tab of its own.

**These are per slot and per weapon type, not per base.** All six Head bases are 2 by 2. The `Cells Wide` and
`Cells High` columns of the Item Bases sheet of `All_Things_Cataclysm.xlsx` carry them.

## What a cell shows

**A piece whose base has a picture shows the picture alone. A piece whose base has none shows its name**, as every piece did
until 2026-12-31. The name is on the tooltip in both cases. The frame and the ground keep the rarity's colour, and nothing is
written over a picture. **A piece is one picture over all its cells**, in one frame. **One worn piece keeps its words although it has a picture: a piece that is disabled**, because its words say so.

- **One picture for each base**, `/Game/Interface/ItemPictures/T_Item_<the base's row name>`, 256 by 256 dots with an empty
  ground. It is drawn from the same model the hand holds, lying from the lower left to the upper right, under one warm light
  with a cool edge.
- **A ring, a necklace or a relic is seen only as its picture**, so `tools/models/small_pieces.py` builds it for the picture alone. It is
  known by its outline: a ring seen from a steep angle with its head up, a necklace with the first links of its chain, a relic upright.
  Its surfaces are the weapons' own real materials, and its wires, claws and borders are as thin as in life (2027-01-02).
- **The picture is found by the name alone** (`FCataclysmItemPictures`): a picture that is added is shown, and no table lists it.
- **A piece that is not square has a second picture in its own shape**, `T_Grid_<the base's row name>`, upright and point up. The bag, the
  gear slots and the cursor show it; the merchant and the forge keep the square one. `tools/inventory_pictures.py` makes them from the
  same models or drawings, so the two never show different things. A base without one shows its square picture in the middle of its cells.
- **A piece fills its cells**: its outline reaches to 4 to 6 pixels from the frame on its longer side. So a chest piece's arms hang down in
  its upright picture, and a belt is seen from lower down. A two-handed crossbow fills its width and leaves cells empty over and under it.
- **A picture keeps its shape** in a cell of any size, and a piece that is held on the cursor shows it as well.
- **The merchant's and the forge's lines show it small, 30 pixels, at their left**, and keep their words.

The weapons are made first, in four batches; `game/docs/weapon-source-assets.md` says which have one. The rings, necklaces and relics have theirs; armor comes
after.

### Dark, worn and dull

**The project owner on the first drawing of this screen, 2026-12-31**: "everything looks a bit too... bright and
shiny/cartoony?" So the rarity is a tint of dark stone and a thin line, and the piece is the brightest thing in its cells:

- **The ground behind a piece** is at most 30 of 255 in its brightest channel, with a saturation of 0.35 at most.
- **The frame** is one line of the monitor at 1080 lines and two from 1440 lines on, at about 60 per cent of the rarity's own brightness and a
  saturation of 0.55 at most. **Its hue is the rarity's**, the same as on the floor, so the eight can be told apart.
- **All these colours are in one small table**, `CataclysmCellColours` in `CataclysmInventoryScreen.cpp`, so that the merchant and the forge can take
  the same ones later.

**The frame's thickness no longer says the rarity.** It did, as a second sign for a player who cannot tell two hues apart: one pixel for each step,
then 1 to 3 pixels in the drawing the coordinator accepted at noon. The ruling after the owner's remark made it one line. **The tooltip names the rarity
in words**, which is what is left as the second sign here, and the names on the dungeon floor keep their borders of 1 to 8 pixels.
**The frames are also below the 3 to 1 contrast** that WCAG asks for the edge of a control (the lowest, Everyday, is about 2 to 1 against its ground).
That is the price of the darker look, taken knowingly; all text keeps 4.5 to 1.

## Where the gear slots sit

**The player's own figure, large, in the gear it wears, between two columns of slots.** It stands on the new-character screen's stage under
its lamps and is turned by dragging. It is made when the screen opens and gone when it closes. A build without the made bodies shows the grey figure.

| Left column, from the top | Between them | Right column, from the top |
| :-- | :-- | :-- |
| Head | the figure | Necklace, and the relic beside it |
| Shoulders | | Chest |
| Gloves | | Belt |
| Main hand | | Off hand |

**Under the figure stand the trousers, the eight rings in two rows of four, and the boots.**

**Two columns and not three.** The first design had a middle column with the head, the chest, the belt, the trousers and the boots in it. That column is
where the figure stands, so it would have covered what the owner asked to see. Path of Exile and Diablo IV keep the figure clear for the same reason.

**The eight rings are a block, and not on the body.** Path of Exile, Last Epoch and Diablo IV all have two rings and can put one on each hand. Eight is a list,
and drawing a list around a figure would push everything else out for six slots that mean nothing positionally.

**A gear slot is as large as the largest piece that goes in it**, in the bag's own cells: the two hands are 2 by 6. An empty slot shows a dark
picture of what belongs there. A two-handed weapon stands in both hands' slots, darker in the second.

## Crafting materials share the bag

**Replaced on 2026-11-22: materials are carried in a tab of their own, one cell per
kind, with no limit,** and gems in another. The project owner: "I think we need to add
tabs to the inventory. One for crafting materials and one for gems. Otherwise you wont
be able to carry any loot". The Storage section of `docs/Cataclysm_GDD_v2.md` states
the rule as it stands. The rest of this section is the reasoning as it was before that
ruling, kept as the record of why the bag was shared at first.

**They did, at first.** The Storage section had decided it and
gave the reason: the choice about what to leave behind "only exists if everything
competes for the same" bag.

Last Epoch and Diablo IV both hold materials somewhere else, and that is the
stronger convenience. It is not adopted, because those games let a player return
to a stash whenever they like, so nothing is being protected from competition
there. Here the competition is the mechanic.

**A material at 1 by 1 competes very cheaply** — one cell out of 240, where a
two-handed weapon costs twelve. That is a real softening of the rule compared
with today, where a material and a greatsword each cost one slot of 48, and it
is worth watching in play rather than pre-empting.

## The gold balance is beside the tabs

**The line above the grid shows the character's gold**, at the right of the tabs. Under the grid
stands how full the bag is: "12 pieces, 57 of 240 cells used". The project owner asked on 2026-11-18
for "the player's total gold" to be "displayed somewhere in the inventory screen"
(issue #2742), so a player can see what they can afford without opening the empire
map.

**Which balance it is.** Gold is not an item and does not take a cell (the Storage
section of `docs/Cataclysm_GDD_v2.md`). An ordinary character's gold is its
lethality mode's, held by the account and shared with the mode's other characters;
a Solo Self-Found character's is its own. The line shows whichever one the
character playing has, and shows nothing when there is no balance to read rather
than a 0 that is not true.

## What the tooltip says

**While a piece is lifted, the pieces in the bag show no tooltip.** It covered the cells and the frame that says where the lifted
piece will land.

**What the item is, and what the character's totals would become if it were
worn.**

The first half exists. The second is issue #832 and is not settled here beyond
the requirement. That issue notes that a stat-by-stat comparison only works when
two items grant the same stats, which two items of one base usually do not, and
that showing the resulting totals answers the player's real question without
needing them to line up. This design takes that reading.

**A weapon's tooltip also says its sub type, its weapon type and how fast it
swings**, which is issue #856. A player choosing a second weapon cannot otherwise
see what the choice costs, because a hit's sub type is the one every weapon swung
agrees on and a mixed pair carries none.

## How it is operated

| Button | On a carried item | On a worn item | On neither, on the panel or beside it |
| :-- | :-- | :-- | :-- |
| Left | Pick it up and hold it on the cursor; a second left click puts it down where its cells are shown | Take it off onto the cursor the same way. While holding an item, wear the held item in this slot; what was here goes into the bag | While holding an item: beside the panel, drop it on the floor; on the panel, nothing: "It does not fit there." Otherwise nothing |
| Right | Wear it | Take it off into the bag | Nothing |

This is issue #853, and it is what Path of Exile, Last Epoch and Diablo all do.

**While a piece is held, the cells it would take are shown under it**: green when they are free, white when it lies on
exactly one other piece and the two would change places, red when it does not fit. Changing places means that the other piece is
then on the cursor. Over two pieces or half outside the bag the press is refused and the piece stays on the cursor.

**A held item pressed onto a gear slot is worn in that slot.** The project
owner's ruling of 2026-11-24 (issue #837, Q5). It puts a weapon into the hand
the player chooses in one press, and the weapon never passes through an empty
hand. A two-handed weapon pressed onto either hand fills both. Every check the
right press makes is made here too: room in the bag for a second weapon coming
off, and the question before the Worn Residue crosses the Consumption Threshold,
which is about the slot pressed. An item that does not go in that slot is
refused and stays on the cursor. Until this ruling the press was refused,
because no rule had been chosen for it. No ARPG source was read for it; it
follows the click-to-place gesture this screen already uses, and is a judgement.

**A press that does not do what was asked says why, above the panel**, for four
seconds (issue #837, Q6): for example "No room in the bag for Greatsword." Until then such a press only wrote to the log, so it looked exactly
like a press that missed.

**Any weapon can be taken off, the last one included.** The project owner,
2026-11-28: "Allow unarmed" (issue #2983). Until then the only weapon worn
could not be taken off, and the owner could not take every weapon off to put
them back in the hands they wanted. A character holding no weapon has no skill
and no attack: "No attack for now", ruled the same day.

**A held item is not a third place an item can be**, and it was described as one
here until 2026-09-02. `UCataclysmInventoryComponent` holds only the number of the
piece that was lifted; the item stays in its slot the whole time it is drawn
on the cursor. That is deliberate, and it is what makes a save taken part way
through a drag lose nothing.

**What a held item looks like.** Issue #878. The item is drawn under the cursor at the size of its cells,
centred on the pointer, and it follows the mouse off the panel as well. The cells it was lifted from keep
their frame, dimmed to about a third, and show no picture: they must not read as full, and must not read as
empty either, since the item is still in them. Centring on the pointer and the dimming are
judgements to be settled in play; no published source was found for where Path of
Exile, Last Epoch or Diablo place a held item relative to the pointer.

**Wearing the held item lets go of it.** Ruled 2026-11-02 under issue #878. A
right click on the item being held puts it on and leaves nothing on the cursor.
The cursor holds a piece's number, and what comes off the body takes the number
that was just given up, so keeping the hold would put
a piece the player never picked up on the cursor. Wearing a different item while
holding one keeps the held one where it is.

## Dropping an item on the floor

**Left click outside the panel while holding an item and it lands on the floor
in front of the character**, in a paused dungeon too, and the character does not walk there. Issue #1190.
On the panel nothing is dropped: a press that misses the cells by a little must not throw a piece away (2026-12-31).

**Why this exists at all.** The Storage section of `Cataclysm_GDD_v2.md` gives
this game no town portal: a player who fills the bag part way down a dungeon
cannot leave, and a dungeon runs 100 to 150 floors at one day each. So a full bag
cannot be sold from, cannot be emptied, and nothing in it can be destroyed.
Dropping is the only release valve there is. It is the third of the four options
in issue #323, "cannot leave; excess drops are left behind", and that option
needs this to be true.

**The existing gesture extended, not a second one added.** The screen is
click-to-pick-up and click-to-place rather than press-and-drag, chosen above
after looking at what the three games do. Dropping is one more place to click
rather than a second way of operating the same screen. Whether press-and-drag
should also work is a separate question and is not decided here.

**It asks for no confirmation, at any rarity.** Decided by the project owner on
2026-09-02. The item lies where it fell and can be picked straight back up, so a
mis-click costs a walk rather than an item, and this is what Path of Exile, Last
Epoch and Diablo all do. The engine keeps that promise by putting the item 150 cm
in front of the character, which is half of the three metres a player can reach a
drop from.

**A crafting material drops as its whole stack.** A carried slot holds one stack
and dropping empties one slot. Dropping part of a stack would need a quantity to
be chosen and there is no screen for choosing one.

**Taking a piece of gear off is still refused when the bag is full**, rather than
dropping it. Taking something off is not a request to put it on the floor, and
quietly leaving a player's gear on the ground because the bag was full is worse
than refusing and saying so.

**The rule that no item is ever destroyed still holds, and dropping is the first
thing that tests it.** Every other operation moves an item between the bag and
the body, so counting worn plus carried before and after is enough. Dropping is
the first that takes an item out of both. The rule it keeps instead is that the
item is on the floor whenever it is not in the bag: the floor is asked first and
the slot is emptied only once the floor has accepted it, so a failure leaves the
item exactly where it was.

`Cataclysm.Drop <carried slot>` does the same thing from the console, through the
same code, so the two cannot drift apart.

## What this does not settle

- **The comparison tooltip's contents.** Issue #832.
- **Filtering.** Last Epoch has it. Nothing here needs it yet and no issue asks for it.
- **The stash screen.** A different container with its own 600 slots.
