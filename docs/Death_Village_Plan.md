# Death's silent village: how a floor is made

**Stage 1 of 3, 2026-12-30: a plan, the pieces and drawings from Blender. Nothing of it is in the game yet**, and nothing here is a decision of
the owner's: the entry in `docs/DECISIONS.md` comes with stage 2, when the floor runs in the game and the owner has seen it. The measure is the four
pictures shown to the owner on 2026-12-24 (road, whole village, chapel door, graves) and the finished lava world.

Normal dungeons of Death are to play here as Demonic ones play on the lava islands: a floor made by chance from a seed, different each time.

## How a floor is made (`tools/models/village_plan.py`, numbers only, no Blender)

A floor is a grid of 4 m cells, as every floor of the game. The camera looks along +X, so the gate is at low X and the chapel at the far end.

1. **Frame.** 54 to 60 cells long, 42 to 46 across, at most 75 from corner to corner (a creature sees across a floor). Three bands of blocks,
   each 8 to 10 cells deep with a cross lane of 2 cells after it, then the graveyard (8 cells) and the chapel (6 x 3 cells).
2. **Road.** A line through the gate, one point in each band and the chapel's door; its three cells are always walked. Four outlines move
   those points: `street`, `bend`, `green` (a hollow with black water in the middle of one band) and `fork` (the road parts round a block).
   Two floors that follow each other never have the same: a dungeon goes through the four in order, from one its seed picks.
3. **Blocks.** Between road and lanes: a yard of 20 to 28 m closed on three sides (one holds the open shed, one the well), or farms of one to
   four plots, each with a house turned up to 16 degrees. A block broader than 44 m gets a lane through it.
4. **Graveyard.** Beds two ranks deep, 3 to 5 cells long, 8 m between them; the nearest row is open. The chapel stands behind, the stairs
   down in its doorway; the stairs cell is the walked cell before the door.
5. **Verge.** Walked ground beside the road's three cells that is no yard and no lane is given up, cell by cell, while every way stays 8 m
   wide and joined. Where 16 m still lie open, two graves or a pile of coffins lie in the middle.
6. **What stands about.** Carts, coffins under the shed and beside the ways, lids, spades, three tables; a fence or dry wall on most sides
   between walked ground and a garden; trees to 32 m outside the floor.
7. **Checked.** `faults(plan)` names every rule a floor breaks; `make` tries again (at most 400 times) until none is broken. Of 192 first
   tries, 175 kept every rule.
8. **Land** (`land(plan)`, 50 cm between corners): level where one walks, stands or is buried; gardens lie 33 cm below to 72 cm above it (the two drawn floors); the
   green's hollow and the dips in the border are 1.2 to 1.8 m deep with water and mist; past a brink of half a metre the land falls 9 m.

## The rules, and what keeps each

| Rule | How it is kept | Checked by |
|---|---|---|
| Ways 8 to 12 m wide, in loops | every walked cell lies in 2 x 2 walked cells; the verge takes the rest; at least 6 pieces can be walked round (measured: 23 to 26) | `narrow`, `pinches`, `islands`, `open_round` |
| Yards of 20 to 30 m | at least two yards of 5 to 7 cells a side | `faults` |
| Two ways round every house | no house's block touches the border, also not at a corner | `islands`, `pinches` |
| Roofs never hide player or enemy | the ground a roof hides (height x tan 30) lies in the house's own plot; a grown tree has no walked cell 4 m before, 20 m behind, 12 m beside it; between camera and walked ground stands a wall (79 cm), never a fence | `hidden`, `faults` |
| Open graves stop walking | their cells are not walked; shots and leaps go over (the game's pit) | tests |
| As many enemies as a hall | 850 to 1050 walked cells x 0.24, the game's own number | tests |
| One lit window in the dungeon | `lit_floor(seed, floors)` names the floor; one model has the window, its door side toward the camera | tests |
| All gravestones turned one way | one number, `CITY_DEGREES` = 8, for every stone | tests |

## Pieces (`tools/models/village_things.py`; FBX and textures are made, not committed)

| Piece | Models | Triangles each | Limit |
|---|---|---|---|
| Plank houses: chimney, prop, fallen roof, barn, small; one with the lit window | 11 | 3,408 to 5,872 | 9,000 |
| Chapel with tower and bent spire | 1 | 6,362 | 20,000 |
| Open shed, well, carts | 4 | 284, 1,104, 1,012 and 1,420 | 3,000 |
| Bed of two graves (one cell): closed, open, one of each | 6 | 3,200 | 3,500 |
| Bare trees (also used small as saplings) | 4 | 1,964 | 3,500 |
| Dry walls of 4 m | 3 | 955 to 1,045 | 1,500 |
| Coffins (closed, ajar, open, lid), gravestones (5), fences (4), tufts (3), spade, table | 18 | 18 to 228 | 900 |

Textures (`village_pictures.py`, numpy, 1024 dots, nothing photographed): grey boards 2 m, frozen turf 4 m, frost 4 m, road 4 x 8 m with cart
ruts, ice and bare footprints toward the city, dug earth 2 m. Chapel, walls and gravestones wear the dungeons' own stone (`stone_pictures.py`).

## The look sample's own models, made light (2026-12-30, after the first sheets)

The first sheets were judged not ready: the pieces above and their ground were coarser than what the owner had seen. So the models of the
four pictures are taken over as they are, from `tools/models/death_village.py` and `death_village_things.py` of the branch
`feat/world-sample` (1b9f7bb55), and only made lighter. `village_scene.py` and `village_scene_things.py` are those two files,
`village_parts.py` and `village_looks.py` what they need of the Void town's and the War field's files. Without `light=1` the scene is the
sample's, point for point; with it:

| What | In the sample | Light | Why it may |
|---|---|---|---|
| A board, a shake, a timber | 192 to 432 triangles | 12, a plain box | at the game's camera 1 cm is one point of the picture; an edge rounded by under 2 cm is not seen |
| A stone of a wall, a chimney, a foot | 192 | 48 | its rounding is 3 to 6 cm and is seen |
| A small stone, a clod | 192 | 12 under 7 cm, else 48 | |
| A round thing (bowl, bell, tyre, rope) | 8 to 40 sides | half of them | |
| A tuft of dead grass | 14 blades, 112 triangles | 5 blades, 10 triangles | |
| A thigh bone, a skull | 578 and 23,268, read from a file | 96 and 198, made by formula | the file's origin is not known to this branch, and the game needs none of it now |
| Cloth | as many points for a rag of 40 cm as for a sheet of 3 m | a point every 4.5 cm | |
| The road | ground of 1.1 cm: clods, ruts, water, prints as shapes | ground of 16 cm, and a picture of 5.12 x 20.48 m that comes again (height, how dark, water) | |
| Dug ground: open graves, heaps | ground of 1.1 cm | ground of 5.3 cm, clods by the surface | |
| A footprint, a handprint | pressed into the ground | a mark of 2 triangles with a picture | 898 of them in the sample village |

In the view of picture 2 (the game's camera, 9.6 m) that is **108,356 triangles in place of 2,665,502**, mist and the player not counted; a
run prints the number (`IN VIEW`) and each piece's (`PIECE`). A house has 15,281 on average, the shed with its coffins 11,630, a stack of
thigh bones 19,923, a cart with its coffins 2,706, the well 3,916, a coffin 312, a table with its bowls 1,256.

Not yet light, because they are not in that view: the chapel's masonry (1.5 million), trees (13,644 each), the thorn hedge, and the land's
ground far from the camera (16 cm everywhere). Not yet pictures: every surface is still a formula of Blender; the game needs them as pictures
that come again. Which of the pieces of the table above stay beside these is decided when the floor is laid out anew.

## Shared

- **With the lava islands:** the size rules (850 to 1050 walked cells, 75 cells, the walk to the stairs), land that is level where one walks and
  at most 78 cm high within 12 m of it, the `Piece` and `stone` builders of `lava_road.py` and the corner colours (brightness, light, third channel:
  here frost instead of ash), the FBX export, and the way the editor imports pieces and textures (`generate_lava_islands.py`).
- **With the Void's town:** blocks, lanes in loops, houses turned and shifted, a chapel that holds the stairs. The town's code makes its own
  blocks; the village needs yards, the verge and the graveyard, so stage 2 writes `FCataclysmVillageMaker` beside `FCataclysmTownMaker`.
- **With every open place:** `ACataclysmOpenGround` (what may stand between camera and walked ground), `OpenAPlace`, the pit obstacle.

## Numbers chosen, and why

Cells walked 850 to 1050 and 0.24 enemies a cell: the lava islands' and the game's. 2 x 2 walked cells everywhere: 8 m is the narrowest way
the brief allows. Yards 5 to 7 cells: 20 to 28 m. Tree room 1, 5, 3 cells: a tree of 16 m hides 9 m behind it and spreads 9 m; with 2 cells a branch reached over walked ground in a drawing. Dry wall 79 cm:
below `LowCm` 85. Tufts 2.6 a square metre on gardens, 0.12 beside the ways: the eye tells walked ground (bare) from verge (grass).

## Not yet proved, and worse than the pictures

Nothing was run in the game: frame time, mist cost, the floor's brightness and how enemies move here are stage 2's to measure. The tier
changes nothing in a floor today, as in the lava world: tier 1 and tier 4 differ by seed and outline only. See the report of stage 1 for what
the drawings still lack beside the four pictures.
