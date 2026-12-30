# Death's silent village: how a floor is made

**Stage 1 of 3, 2026-12-30: a plan, the pieces and drawings from Blender. Nothing of it is in the game yet**, and nothing here is a decision of
the owner's: the entry in `docs/DECISIONS.md` comes with stage 2, when the floor runs in the game and the owner has seen it. The measure is the four
pictures shown to the owner on 2026-12-24 (road, whole village, chapel door, graves) and the finished lava world.

Normal dungeons of Death are to play here as Demonic ones play on the lava islands: a floor made by chance from a seed, different each time.

## How a floor is made (`tools/models/village_plan.py`, numbers only, no Blender)

A floor is a grid of 4 m cells, as every floor of the game. The camera looks along +X, 60 degrees down, and never turns; the city lies at -X.

1. **Not a town plan.** Places are thrown into the village's outline by chance, and every block is the land nearest one of them, measured
   over ground that noise has pulled out of true: the blocks are shaped as dried mud cracks. The ways are where two blocks meet, so they
   bend, meet in threes and never run in rows; one runs all round the village. A way is 8 m wide, 12 m where two blocks lie side by side
   for three cells up the screen. As many places are thrown as give 930 to 1030 walked cells.
2. **Five outlines**, `end`, `mound`, `side`, `hamlets`, `wood`: the chapel with its graves at the far end; on a mound in the middle with
   the way round it; at one side; between two hamlets, where the village has a waist; and a village with a wood that takes a bite out of
   it. Two floors that follow each other never have the same (`outline_of`).
3. **Yards** of 20 to 24 m where three blocks meet, with a well, or a cart and the well and the coffin makers' trestles, in their middle.
4. **Houses stand at the way**, at the side of their block that is nearest the camera or at its sides, 1.2 to 2.6 m from the walked cells,
   door to the way, garden behind them, each turned as the way runs there and up to 9 degrees more. The far side of a block, which is the
   near side of the way beyond it, has low things only. Of twelve houses (six forms, two makes each) never two of one make within 30 m.
5. **The chapel** with its graveyard fills its own block; an open grave has a strip of its own ground, 4 by 2 m.
6. **What stands at a way** stands within 1.2 m of the walked cells themselves: fences, dry walls, thorn hedges, rows of gravestones,
   carts; what lies about lies within 4.6 m. The camera's picture reaches only 1.1 m past the side of a cell before the player.
7. **The picture rule.** From the middle of every walked cell the camera's picture at 8 m (3.1 m before the player to 5.1 m beyond, 14 m
   wide before and 23 m beyond) holds a large thing within 9 m (a house, a shed, a cart, the well, the chapel, or three gravestones as a
   row) and six small ones. Where it does not, gravestones take the place of a fence, and bones, lids, skulls, a cloth or a trail of bare
   feet are laid on the way itself. `faults(plan)` names every cell that still fails, and `make` throws the attempt away.
8. **Checked.** `faults(plan)` names every rule a floor breaks; `make` tries again, at most 60 times. Over seeds 1 to 200 every floor kept
   every rule; 88 attempts were thrown away, at most 9 for one seed: 51 had no place for the chapel, 21 were longer than 75 cells from
   corner to corner, 16 had the stairs too near the gate. None was thrown away for the picture rule.

## The land (`tools/models/village_land.py`, a point every 50 cm)

Level where one walks, to the very sides of the cells. Beside the ways it follows the smoothed distance to them and noise, never the sides of
cells: gardens that roll by half a metre, a bank (50 cm) or a ditch (45 cm) beside a way here and there, a pond 1.1 m deep with ice, under
the chapel of `mound` its mound (about 2 m in the drawn floor), and outside the way that runs round the village the brink: 5 to 14 m out
the land falls 12 m into the mist. Under a house, a shed, a cart, the well and an open grave it is level again. Trodden earth follows the
ways' smoothed middle, so frosted earth reaches into their corners.

## The rules, and what keeps each

| Rule | How it is kept | Checked by |
|---|---|---|
| Ways 8 to 12 m wide, in loops | every walked cell lies in 2 x 2 walked cells; at least 6 pieces can be walked round (drawn floors: 16 to 19) | `narrow`, `pinches`, `islands` |
| Yards of 20 to 30 m | at least two yards of 5 or 6 cells a side | `faults` |
| Two ways round every house | every house stands in a block with ways all round | `islands` |
| Roofs never hide player or enemy | the ground a roof hides (height x tan 30) holds no walked cell, for houses, sheds and the chapel; no tree before walked ground | `hidden`, `faults` |
| A large thing and six small ones in every view | see 7 above | `views`, `empty_views` |
| Nothing looks copied | no two houses of one make within 30 m; every gravestone and coffin has its own turn; heaps of bones and cloths 30 m apart; two trails of feet 7 m apart; what is laid on a way has none of its make within 15 m where that can be kept (of about 740 such things on a floor, 15 to 30 pairs lie nearer) | `faults`, tests |
| Open graves stop walking | their cells are not walked; shots and leaps go over (the game's pit) | tests |
| As many enemies as a hall | 850 to 1050 walked cells x 0.24, the game's own number | tests |
| One lit window in the dungeon | `lit_floor(seed, floors)` names the floor; one model has the window, its door toward the camera; a floor without such a house has none | tests |

## Pieces (`tools/models/village_pieces.py`), each a model of its own with its origin on the ground

90 pieces, 432,282 triangles together: `python tools/models/village_pieces.py` lists them. They are the look sample's models, made light (next
section), taken apart. Thirteen houses (chimney, prop, fallen in, barn door, roof half gone, small; two makes each and the lit one) of 7,728
to 16,378 triangles; three sheds (4,432 to 9,246); two carts (2,340 and 3,024); the well (1,204); the chapel (124,428); four trees of 888
with a lighter step of 312; gravestones 72 to 396; six open graves with their strip of ground (about 5,400); coffins 240 to 822; fences 60 to
84; four stacks of bones (12,000 to 17,500); hedges, walls, washing line, trestles, crate, spade, bucket, skulls, nine makes of loose bones, two cloths, and
three trails of bare feet (marks of two triangles).

## Surfaces as pictures that come again (`village_bake.py`, `village_surfaces.py`)

Each surface of the look sample is drawn once on a level sheet (colour, roughness, slopes), made to come again without a seam, and its height
read back from its slopes. Fourteen pictures, none over 2048 points, 4 to 8 m wide: two frosted earths (8 m and 6.4 m, mixed by a third
picture of 51.2 m so that neither is seen to come again), trodden earth, dug earth, the road (5.12 x 20.48 m: ruts, clods, and ice in the
deepest ruts that is smooth and dark so that the moon glints in it), boards, roof shakes, coffin boards, field stone, chapel stone,
gravestone, bark, bone, cloth. Frost on what looks up comes from one picture of 8 m. A piece's points carry its own tone, and every piece
lies on another part of its picture. `village_draw.py` draws a floor with these pictures and not with the sample's formulas.

## The look sample's own models, made light (2026-12-30, after the first sheets)

The first sheets were judged not ready: their pieces and ground were coarser than what the owner had seen. So the models of the
four pictures are taken over as they are, from `tools/models/death_village.py` and `death_village_things.py` of the branch
`feat/world-sample` (1b9f7bb55), and only made lighter. `village_scene.py` and `village_scene_things.py` are those two files,
`village_parts.py` and `village_looks.py` what they need of the Void town's and the War field's files. Without `light=1` the scene is the
sample's, point for point; with it:

| What | In the sample | Light | Why it may |
|---|---|---|---|
| A board, a shake, a timber | 192 to 432 triangles | 12, a plain box | at the game's camera 1 cm is one point of the picture; an edge rounded by under 2 cm is not seen |
| A stone of a foot or a dry wall | 192 | 48; 12 in a wall, a chimney, the well | its rounding is 3 to 6 cm and is seen where it lies alone |
| A small stone, a clod | 192 | 12 under 7 cm, else 48 | |
| A round thing (bowl, bell, tyre, rope) | 8 to 40 sides | half of them | |
| A tuft of dead grass | 14 blades, 112 triangles | 5 blades, 10 triangles | |
| A thigh bone, a skull | 578 and 23,268, read from a file | 96 and 198, made by formula; a bone under others has no shaft | the file's origin is not known to this branch |
| Cloth | as many points for a rag of 40 cm as for a sheet of 3 m | a point every 4.5 cm | |
| The chapel's masonry | 1.5 million | a box for each stone, 124,428 with roof and spire | |
| A tree | 13,644 | 888: trunk and boughs round, twigs as strips; 312 farther than 25 m | |
| The road | ground of 1.1 cm: clods, ruts, water, prints as shapes | level ground and the road's picture | |
| A footprint, a handprint | pressed into the ground | a mark of 2 triangles with a picture of its depth | |

In the view of picture 2 (the game's camera, 9.6 m) that was 108,356 triangles in place of 2,665,502.

## Triangles in one view (`python tools/models/village_land.py <seed> <floor> <outline>`)

Counted from the middle of every walked cell, a piece whole as soon as its box touches the picture, as an engine culls; tufts within 30 m;
the ground in pieces of 16 m with a point every metre (the drawing has one every 50 cm, because it carries in its points what the game reads
from a picture of the floor). The five drawn floors (seeds 11 to 15, floor 1):

| | end | mound | side | hamlets | wood |
|---|---|---|---|---|---|
| Median view | 17,198 | 18,918 | 17,098 | 18,310 | 16,900 |
| Nine views of ten hold at most | 34,312 | 32,682 | 30,796 | 33,449 | 31,194 |
| Fullest view | 147,060 | 145,604 | 151,856 | 148,238 | 152,910 |
| Whole floor, pieces only | 1.66 million | 1.81 million | 1.81 million | 1.63 million | 1.82 million |

The fullest view is always the one that holds the chapel (124,428). Tufts are 18,000 to 23,000 a floor and 0 to 1,770 triangles in a view.

## Shared

- **With the lava islands:** the size rules (850 to 1050 walked cells, 75 cells), land that is level where one walks, and the way the
  editor imports pieces and textures (`generate_lava_islands.py`).
- **With the Void's town:** blocks, ways in loops, houses turned, a chapel that holds the stairs. The village cuts its blocks another way, so
  stage 2 writes `FCataclysmVillageMaker` beside `FCataclysmTownMaker`.
- **With every open place:** `ACataclysmOpenGround` (what may stand between camera and walked ground), `OpenAPlace`, the pit obstacle.

## Numbers chosen, and why

Cells walked 850 to 1050 and 0.24 enemies a cell: the lava islands' and the game's. 2 x 2 walked cells everywhere: 8 m is the narrowest way
the brief allows. The picture 3.1, 5.1, 7.0, 11.5 m: what the camera's arm of 8 m shows of level ground when it looks at the player's feet;
the game's camera looks 90 cm higher and shows 1.2 m more beyond, so the rule is the stricter of the two. Stairs at least 24 steps from the
gate and 3 tenths of the longest walk (44 and 7 while the chapel was always at the far end): on the mound the chapel is in the middle.
Houses of one make 30 m apart: a view is 23 m wide. Things at a way within 1.2 m of the walked cells: the picture ends 1.1 m past the cell
before the player. Tufts about 0.9 a square metre on land that is not walked: close to the sample's.

## Not yet proved, and worse than the pictures

Nothing was run in the game: frame time, mist cost, the floor's brightness and how enemies move here are stage 2's to measure. The tier
changes nothing in a floor today. **A house or a shed is in 49 to 60 of 100 views, not in nearly every one**: on the near row of a way that
runs across the screen the picture ends before the houses beyond it, and before such a way no house may stand. **Seen from straight above,
what stands at a way follows the 4 m sides of the cells**, because bodies are stopped there and the picture is so shallow; the trodden earth
and the land do not. The views from the camera are mostly ground: a way of 8 to 12 m fills the middle of every picture.
