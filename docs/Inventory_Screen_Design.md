# Inventory and Gear Screen

How the carried inventory and the worn gear are laid out and operated. Written
for issue #854, after the project owner played on 2026-08-23 and reported that
the whole screen was bad and should follow what Path of Exile and Last Epoch do.

**This describes the screen being built, not the screen that exists.** The game
today draws 48 identical cells beside a panel of nineteen gear slots, every item
occupies exactly one cell, and the cells are up to 112 pixels across. Everything
below is the target. The section at the end says which parts have landed.

## What was already decided, and by whom

**Items occupy different numbers of cells.** Decided by the project owner on
2026-08-23 in issue #855: "yes, build item footprints ... a two-handed weapon is
2 wide by 6 high, and the cells themselves get smaller." The same decision states
that this game follows Path of Exile here rather than Last Epoch, which
deliberately removed footprints, and that the choice was made knowingly.

Everything below builds on that. The footprint question is not reopened here.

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
perfectly, and about 239 at 85 per cent, because rectangles of mixed sizes do not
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
average footprint of a drop is 3.55 cells, so 48 items need 170 cells packed
perfectly; at a realistic 85 per cent, 48 items need about 201. The 240 cells
hold that. (Counted the same way the 55 bases come to 3.55 too: 4.24 counted a
weapon as 14 bases in 55 where it is one drop in eleven.)

**Why 12 rows.** A two-handed weapon is 6 cells high, so 6 is the floor. Twelve
means a weapon never has to land in an exact-fit column, and it lets the gear
panel beside it be the same height so the two align.

## Cell size

**48 pixels at most, shrinking to fit the viewport, and never below 20.**

The screen today allows up to 112 pixels per cell, which is what the play test
called far too large. Path of Exile and Diablo IV both sit near 48 pixels at a
1920 by 1080 viewport, and a cell has to hold an icon rather than an image.

The whole screen fits: 20 bag cells plus 8 gear cells is 28 across, which at 48
pixels with 4-pixel gaps is 1452 pixels, inside the 1651 the panel is given on a
1920-wide viewport. Twelve rows is 620 pixels plus the header, inside the 778 a
1080-high viewport gives. On a smaller viewport the cell shrinks and nothing
reflows.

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
| One-handed weapon | 1 by 3 | 3 |
| Shield | 2 by 3 | 6 |
| Two-handed weapon | 2 by 6 | 12 |
| Crafting material | 1 by 1 | 1 |

**A shield is 2 by 3 and not 1 by 3**, even though it is a one-handed weapon
everywhere else in this design, because it is the one one-handed piece that is
broad rather than long.

**A crafting material is one cell whatever the quantity.** Materials stack, and
the Storage section already says a stack of any size is one place in the bag.

**These are per slot, not per base.** All four Head bases are 2 by 2. A base
needs its own footprint only if it should differ from its slot, and none does
today. Issue #855 adds the columns to the Item Bases sheet of
`All_Things_Cataclysm.xlsx` that carry this.

## What a cell shows

**A piece whose base has a picture shows the picture alone. A piece whose base has none shows its name**, as every piece did
until 2026-12-31. The name is on the tooltip in both cases. The frame keeps the rarity's colour and thickness, and nothing is
written over a picture. **One worn piece keeps its words although it has a picture: a piece that is disabled**, because its words say so.

- **One picture for each base**, `/Game/Interface/ItemPictures/T_Item_<the base's row name>`, 256 by 256 dots with an empty
  ground. It is drawn from the same model the hand holds, lying from the lower left to the upper right, under one warm light
  with a cool edge.
- **A ring, a necklace or a relic is seen only as its picture**, so `tools/models/small_pieces.py` builds it for the picture alone. It is
  known by its outline: a ring seen from a steep angle with its head up, a necklace with the first links of its chain, a relic upright.
- **The picture is found by the name alone** (`FCataclysmItemPictures`): a picture that is added is shown, and no table lists it.
- **It is square and keeps its shape** in a cell of any size, and a piece that is held on the cursor shows it as well.
- **The merchant's and the forge's lines show it small, 30 pixels, at their left**, and keep their words.

The weapons are made first, in four batches; `game/docs/weapon-source-assets.md` says which have one. The rings, necklaces and relics have theirs; armor comes
after.

## Where the gear slots sit

**A character figure with the eleven body slots around it, and the eight rings in
their own block below.**

The eleven keep the three-column arrangement the gear panel already uses, read
around the figure rather than as a list:

| Left | Centre | Right |
| :-- | :-- | :-- |
| Shoulders | Head | Necklace |
| Gloves | Chest | Relic |
| Main hand | Belt | Off hand |
| | Pants | |
| | Boots | |

**The eight rings are a 4 by 2 block beneath the figure**, and not on the body.
Path of Exile, Last Epoch and Diablo IV all have two rings and can put one on
each hand. Eight is a list, and drawing a list around a figure would push
everything else out to make room for six slots that mean nothing positionally.

**A gear slot is drawn at the footprint of the item it accepts**, in the same
cell unit as the bag, which is what Path of Exile does. The two weapon slots are
therefore 2 wide by 6 high. The panel comes to 8 cells wide by 12 tall, the same
height as the bag.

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

## The gold balance is on the header line

**The header above the carried grid shows the character's gold**, after the count of
slots: "Carried    12 / 48        1,234 gold". The project owner asked on 2026-11-18
for "the player's total gold" to be "displayed somewhere in the inventory screen"
(issue #2742), so a player can see what they can afford without opening the empire
map.

**Which balance it is.** Gold is not an item and does not take a cell (the Storage
section of `docs/Cataclysm_GDD_v2.md`). An ordinary character's gold is its
lethality mode's, held by the account and shared with the mode's other characters;
a Solo Self-Found character's is its own. The header shows whichever one the
character playing has, and shows nothing when there is no balance to read rather
than a 0 that is not true.

## What the tooltip says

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

| Button | On a carried item | On a worn item | On neither panel |
| :-- | :-- | :-- | :-- |
| Left | Pick it up and hold it on the cursor; a second left click puts it down under the cursor | Take it off onto the cursor the same way. While holding an item, wear the held item in this slot; what was here goes into the bag | While holding an item, drop it on the floor. Otherwise nothing |
| Right | Wear it | Take it off into the bag | Nothing |

This is issue #853, and it is what Path of Exile, Last Epoch and Diablo all do.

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
seconds (issue #837, Q6): for example "There is no room in the bag, so nothing
was moved." Until then such a press only wrote to the log, so it looked exactly
like a press that missed.

**Any weapon can be taken off, the last one included.** The project owner,
2026-11-28: "Allow unarmed" (issue #2983). Until then the only weapon worn
could not be taken off, and the owner could not take every weapon off to put
them back in the hands they wanted. A character holding no weapon has no skill
and no attack: "No attack for now", ruled the same day.

**A held item is not a third place an item can be**, and it was described as one
here until 2026-09-02. `UCataclysmInventoryComponent` holds only the slot number
the cursor is pointing at; the item stays in its slot the whole time it is drawn
on the cursor. That is deliberate, and it is what makes a save taken part way
through a drag lose nothing.

**What a held item looks like.** Issue #878. The item is drawn under the cursor
as the cell it came from, at a cell's size, centred on the pointer so it sits
over the cell a press would put it in, and it follows the mouse off the panels as
well. The slot it was lifted from keeps its frame, at its rarity's colour and
thickness but dimmed to about a third, and shows no name or count, because those
are on the cursor now: a lifted cell must not read as full, and must not read as
empty either, since the item is still in it. The line above the grid still says
"holding" and the item's name. Centring on the pointer and the dimming are
judgements to be settled in play; no published source was found for where Path of
Exile, Last Epoch or Diablo place a held item relative to the pointer.

**Wearing the held item lets go of it.** Ruled 2026-11-02 under issue #878. A
right click on the item being held puts it on and leaves nothing on the cursor.
The cursor holds a slot number, and what comes off the body lands in the first
free slot, which is usually the one just emptied, so keeping the hold would put
a piece the player never picked up on the cursor. Wearing a different item while
holding one keeps the held one where it is.

## Dropping an item on the floor

**Left click outside both panels while holding an item and it lands on the floor
in front of the character.** Issue #1190.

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

## What has to change elsewhere, and what is holding it

**The Storage section of `Cataclysm_GDD_v2.md` still says "48 slots, four rows of
twelve" and "one item takes one slot whatever it is", which is the opposite of
this document.** That is deliberate and the sentence is left alone here, because
`tools/tests/test_carried_inventory_is_forty_eight_slots.py` reads that exact
sentence and asserts the engine's `SlotCount`, `Rows` and `Columns` match it. The
sentence and the C++ change together when issue #855 lands, and that test is what
keeps them together. Changing the sentence now would only break the guard.

`Save_System_Design.md` states the same 48 and is checked by the same test.

**The bag is a flat array indexed by slot number**, and that is the substantial
work rather than the drawing. Issue #855 lists it: `AddItem` answers which index
an item went to, `UCataclysmWearing` passes carried slot indices throughout, the
`Cataclysm.Equip` console command names a slot 0 to 47, and the save format
records what is carried. "Is there room" becomes "is there a free rectangle".

## What this does not settle

- **A footprint for each item base**, and the workbook columns that carry them. Issue #855. Note issue #331: a change that adds a workbook column cannot be completed from a git worktree.
- **What happens to a save written before the change.** Issue #855.
- **The comparison tooltip's contents.** Issue #832.
- **Sorting and filtering.** Last Epoch has both. Nothing here needs them yet and no issue asks for them.
- **The stash screen.** A different container with its own 600 slots, and it needs issue #529 before it persists at all.
