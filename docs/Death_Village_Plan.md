# Death's silent village: how a floor is made

**Stage 1 of 3, 2026-12-30: a plan, the pieces and drawings from Blender. Nothing of it is in the game yet**, and nothing here is a decision of
the owner's: the entry in `docs/DECISIONS.md` comes with stage 2, when the floor runs in the game and the owner has seen it. The measure is the four
pictures shown to the owner on 2026-12-24 (road, whole village, chapel door, graves) and the finished lava world.

Normal dungeons of Death are to play here as Demonic ones play on the lava islands: a floor made by chance from a seed, different each time.

## To build this in the engine: one page (2026-12-30, after step B7 and its six corrections)

The drawings are finished; the order of the village is accepted by the coordinating session (one walled churchyard at the chapel, houses
in groups, lanes, open places). **Where a paragraph further down differs from this page, this page holds.** The whole picture beside
December's is `C:/f2_shots/sheets/village_b7_whole_beside_december.jpg`; the floors from above and the views are beside it there.

**Which file makes what** (all in `tools/models/`; Python with numpy, Blender only where named).

| File | What it makes |
|---|---|
| `village_plan.py` | A floor from a seed, numbers only: `make(seed, floor, lit, outline)` gives a `Plan`, `faults(plan)` names every rule it breaks. `python tools/models/village_plan.py <seed> [floor] [picture.png] [outline]` draws it as blocks, `many 200` makes 200 floors. |
| `village_scenes.py` | The 74 variants of the 11 kinds of scene, composed by hand: each thing's piece, place and turn in the scene's own measure. |
| `village_land.py` | `land(plan)`: the ground on a grid of 545 x 545 points, 0.5 m apart (height, mud, fresh earth, the lanes, worn, lee, dry, soot, ice, where frost lies). `placed(plan, ground)`: every piece's name, x, y, height, turn. `tufts`, `stones`. `in_views`: the triangles in each camera view. |
| `village_pieces.py` | The 135 pieces as meshes with their origin on the ground: `piece(name)` gives corners, faces, places in the picture and a tone for each look. `python tools/models/village_pieces.py` lists them. |
| `village_scene.py`, `village_scene_things.py`, `village_parts.py`, `village_looks.py` | December's look sample, taken over: the shapes the pieces are cut from. Only `light_tree` and what `LIGHT` switches are this stage's. |
| `village_surfaces.py`, `village_bake.py` (Blender) | The 14 surfaces as pictures that come again, and two masks, written to a folder (`C:/f2_shots/pictures`, not in git). |
| `village_draw.py` (Blender) | A floor drawn with pieces and pictures. `ground_look` is the ground's whole recipe as nodes, `piece_look` a piece's: both are what an Unreal material has to do. |
| `village_measure.py`, `village_reference.py`, `village_december.py`, `village_sheets.py` | Measures of a view, December's scene from the game's camera, sheets. Not needed in the game. |

**The pieces: 135, 418,642 triangles together.** The chapel 68,784. Thirteen houses and the burnt one 7,728 to 16,378; three sheds 4,432
to 9,246. Bones: four straight stacks 12,072 to 17,454, four other forms 5,316 to 6,996, nine makes of loose bones 288 to 870, skulls
594. Six open graves with their own strip of ground 2,772 to 3,236; ten gravestones and crosses 72 to 396. Eight trees: four thin 984,
four grown 2,304, and for each a lighter make for 25 m and more (312 and 564). Two thorn hedges 3,016 and 3,192; five dry walls 1,128
to 1,848 (`wall_1` whole, `wall_2` fallen, `wall_3` to `_5` the churchyard's); three fences 60 to 84 and one with a cloth 1,574; two
carts 2,340 and 3,024; the washing line 4,090; well 1,204; makers' rack 1,260; table 1,256; crate 1,502; two heaps of shavings 1,104
and 1,344; two cloths 1,116 and 1,120; coffins and lids 120 to 822; and small things under 500 each (bell, candles, bucket, spade,
bench, trestles, doors, planks, rails, stakes, stones, roots, wheel, rope, straw, gallows, three trails of bare feet of 12 to 24).

**Texture sets: 14, each colour, slopes, roughness and height, seamless.** `earth_a` (frosted earth, 8 m, 2048 points) and `earth_b`
(bare earth, 6.4 m, 2048); `trodden` (5.12 m, 1024); `dug` (4 m, 1024); `road` (5.12 m wide and 20.48 m long, 512 x 2048, with a mask
of where its ruts are); and nine of 4 m and 1024 points for the pieces: `boards`, `shakes`, `coffin`, `field_stone`, `chapel_stone`,
`grave_stone`, `bone`, `cloth`, `bark`. Two masks of 512 points: `frost` (8 m) and `which` (51.2 m). A piece's faces name a look, and
a look names its picture: wood `boards`, roof `shakes`, coffin `coffin`, stone `field_stone`, mortar `chapel_stone`, grave
`grave_stone`, bark and thorn `bark`, rope and linen `cloth`, bone `bone`, clod `dug`; iron, dark, ware, root, carved and leather are
one colour each (`village_draw.PLAIN`). Every corner carries a tone that scales the colour by 0.62 to 1.38 (bark 0.90 to 1.10); stone
is 0.60 of its picture; faces that look up carry frost (roof 0.62, wood 0.40, thorn 0.30, coffin and bark 0.22, stone 0.20, grave 0.15).

**How a floor is composed from a seed.** `make` draws its chance from `numpy.random.default_rng([seed, floor, attempt])`, checks the
floor with `faults` and tries the next attempt until one keeps every rule (60 at the most; on 200 floors the most was 17 and the average 1.95).
The steps, in `Maker.plan`: the outline (one of `end`, `mound`, `side`, `hamlets`, `wood`) and its walked cells of 4 m; the chapel and
its churchyard; the pond (`side`); the makers' yard; two to four groups of three to six houses round a court; places kept open for a
fight; the scenes on their islands; the road from the gate through the churchyard's gate to the stairs, and a side track into every
group; the houses of the rim in rows; each house's lot and yard; trees inside; what stands in bare cells; the one lit window and two
candles; scenes on the walked ground; foot paths; the rim's fences; the belt of trees. A `Plan` holds: `cells`, `block` (the island of
each cell), `walked`, `houses`, `things` (piece, x, y, turn, kind, scene), `graves`, `trees`, `road`, `tracks`, `ways`, `church`,
`gate`, `groups`, `yards`, `pond`, `marks`, `obstacles`. Metres; x is up the screen, y across.

**The rules the tests hold** (`tools/tests/test_village_plan.py`, 44 tests, and `faults` for every floor made). Walking: every walked
cell is reached; two ways round every island but the churchyard; no lane of 4 m is the only way to a part; what stands on walked
ground has 2.5 m free on one side and 8 m to the next (a trunk 6 m); something stands in every cell that stops the player; the land
is level where one walks and under an open grave. Order: one churchyard with its wall, gate, 45 to 70 graves in four or five dug
fields and 60 to 300 old graves in rows; one field of fresh graves outside; two to four groups; two to four open places of 20 to 28
m; 55 to 75 scenes, no variant more than three times or twice within 45 m; nothing that people left outside a scene; no piece of dry
wall alone. Looks: three of four views hold something built or grown; frost on 37 of 100 of the floor in large areas, none on roads
and round open graves; a grown tree's boughs never lower than 1.9 m, two at the most in a view of an open place, a belt behind the
rim; one lit window. Cost: no view over 120,000 triangles, a view of graves under 70,000 (ten floors: fullest 53,790 to 84,458,
middle view 15,907 to 21,097).

**What I would do first in the engine.**

1. **Decide how a floor reaches the game, and I would bake.** The plan is 2,350 lines of numpy; ported to C++ it is weeks, and its rules
   are held by Python tests. Bake floors instead: for each outline some dozens of seeds, each written as one file (the `Plan`, the
   land's layers, `placed`, `tufts`, `stones`), and the game takes the file its dungeon's seed names. A floor is then still different
   each time, and every one was checked by `faults` before it shipped. This needs the owner's yes: it is not "made in the game".
2. **One floor first**, `hamlets` seed 41, the one in the whole picture: write the exporter that is still missing (FBX of the 135 pieces
   from `village_pieces.piece`, which `village_draw.build` already turns into Blender meshes), import them as static meshes, and
   set them down by `placed` as instanced meshes.
3. **Two materials.** One for all pieces: the look's picture, times the corner's tone, frost where the face looks up. One for the
   ground, after `ground_look`: the land's layers as two pictures of 545 points over the floor, `earth_b` under `earth_a` where
   `cold` passes one half with the rim torn by `frost` and `which`, `trodden`, `dug`, the road's picture by the lane's own place
   (`lane` holds metres along and across), the churned band, ice.
4. **The ground** as one mesh of the land's heights with the open graves' strips cut out (the pieces bring their own); tufts
   (30,000 to 34,000 a floor, ten triangles each) and small stones as instanced meshes, tufts only within 30 m of the camera.
5. **Walking** from `plan.walked`: a cell of an island stops the player, an open grave too. Trees and roofs must not hide a fight:
   what of a tree is nearer to the camera than 5 to 6.2 m is not drawn (`village_measure.NOT_DRAWN`), its shadow stays; the
   lighter tree from 25 m.
6. **Then measure**: frame time in the fullest view, the mist's cost, the moon at 38 degrees and the floor's brightness against
   the lava world. None of that was measured here.

## In the game: the first part (2026-12-30, branch `feat/deaths-village`)

One floor, the outline `hamlets`, seed 41, floor 1, can be raised in the sandbox: `Cataclysm.DeathVillage 41 yes` in
`/Game/Maps/L_Sandbox`. No enemies, stairs, modifiers or sounds, and no dungeon leads there. **Nothing of this had been compiled,
built, imported or seen in the engine when this section was written**: it describes what the code is written to do. The
compile check read the C++; the first machine turn (`C:/f2_shots/turn/village_turn.sh`) builds, imports, tests, films and measures.

**Floors are baked.** `python tools/bake_village_floor.py <folder> [outline] [seed] [floor]` makes the plan, refuses one that
breaks a rule, and writes ONE packed file, `<outline>_<seed>_<floor>.cvf`: 242 KB for this floor (4.5 MB unpacked). Its head
holds a sum of its bytes, which the game checks before it unpacks anything. The game
reads it (`FCataclysmVillageFile`) and knows no rule of the village. The files lie in `game/Content/Dungeons/Village`, go into git
through LFS, and are staged into a package as loose files by `+DirectoriesToAlwaysStageAsUFS` in `DefaultGame.ini`. **That a
packaged game finds them has not been tried.** A file that is missing, cut off or damaged gives no floor and one sentence in the
log, and stops nothing.

| Part of the file | What it holds |
|---|---|
| `HEAD` | seed, floor, 68 cells of 4 m, 545 points of the land every 0.5 m, the outline's name |
| `WALK`, `BILT` | a byte for every cell: walked or not; a byte for every metre: built on or not |
| `HIGH` | the land's height in half centimetres, as differences along a row and from the row before (75 KB packed) |
| `HOLE` | the squares of the land left out, because an open grave brings its own ground |
| `LAYR` | ten layers of the ground, a byte each: `cold`, `lee`, `dry` at every second point and in 6 bits; `worn`, `mud`, `fresh`, `soot`, `ice`, `on`, `churn` at every point (121 KB packed) |
| `LANE` | for every point near the road: how far along it and how far to its side, for the ruts |
| `NAME`, `PIEC` | the models' names, and 1,180 pieces: model, place, turn, size, how light its fresh wood is |
| `STOP` | 77 boxes on walked ground that stop a body: what stands there, and every open grave |
| `LAMP`, `ROAD`, `VIEW` | the lit window's two lamps and the candles; the road, a point a metre; where the film stands |

**Stored coarser, to stay under 300 KB:** where frost lies (`cold`, `lee`, `dry`) is kept every metre and in 64 steps, because
it changes over metres. **Worked out in the game and not stored:** tufts of dead grass and fine stones
(`ACataclysmVillageGround::Sow`), by a rule from the layers with chance from the seed, so the game's tufts are not the
drawing's, tuft for tuft. The first file, with everything at every point and the tufts in it, was 625 KB.

**In the world** (`ACataclysmVillageGround`): the land in 64 parts of 34 m with the graves' holes left out; every piece an
instance of its model, one component a model; tufts and stones in pieces of 16 m that the engine leaves out past 30 m; an
unseen block under every run of walked cells, a thin one along every side where walked ground ends (the profile of the game's
pits), one for each `STOP`; the level's sun made the moon and its sky light the night's; the lit window and the candles as
lights of their own. `tools/models/village_export.py` writes the 135 pieces, four tufts and three stones as FBX out of Blender
with their tone as vertex colour, and `tools/generate_village.py` imports them and makes the materials under
`/Game/Models/Village`: `M_Village_Piece` with one instance a look, `M_Village_Ground`, `M_Village_Tuft`, three small ones.

**A tree or a roof never hides a fight.** Every look of a piece thins out by a pattern of points between 5 and 6.2 m from the
camera and is gone nearer than that, and its shadow stays: the material's mask is 1 in the shadow pass.

### What differs from the drawing, and why

| The drawing | The game | Why |
|---|---|---|
| Frost's rim and the earth's two kinds follow the cells of the picture `which` | Chance at two sizes from the world's place (`T_Village_noise`) | The cells showed as straight edges at the frost's rim (the order of 2026-12-30) |
| Fresh coffins and boards as light as their pictures are | The coffin's look is darkened to 0.72, and lightened again by a number of each place only in the makers' yard | At most 1.3 times the ground's brightness, 1.6 in the makers' yard (the order). A judgement from the pictures' own lightness: not measured in the engine |
| A long roof of even shakes | Old shakes: 11 in 100 gone, uneven lengths, slid, moss and frost | It read as corrugated iron (the order). December's own sample is unchanged |
| Short dark hedges alone in the open | A hedge of no scene with no other hedge, wall or fence within 6 m is replaced by field stones when the floor is baked: 6 of 23 here | The order. The cell still holds something that stops one |
| Tufts at a place every 0.6 m | A place every 0.3 m, 3.5 a square metre off the walked ground; half as many and lower on it, fewer the more feet wore the earth; none in mud, on churned earth or on the road | Bare earth is to read as frozen grass, with earth only where people walked (the order) |
| Lanes as `ground_look` draws them | Lighter and browner than the ground, the ruts wide and shallow, as December's road | The order |
| Wall and stones at 103 to 127 of 255 | Stone and grave stones darkened to 0.36, mortar to 0.45 | Lit tops at most 100 of 255 (the order). Not measured yet |
| Mist in six sheets where the land lies low, and thin sheets among the graves of a group | A height fog that halves every 50 cm above 1.5 m under the walked ground; no thin sheets among the graves | One fog costs nothing more to draw than none. The engine's editor holds this falloff to a tenth of it; the renderer does not. **Not seen** |
| A tree farther than 25 m has 312 triangles | Every tree is its 888 | A far tree is not built in this part. The measure of the fullest view says whether it is needed |
| Tufts within 30 m of the camera, thinning out | A piece of 16 m of them whole, or not, past 30 m | Nothing is seen that far from the game's camera, which sees about 17 m |
| The land throws shadows | The land throws none; pieces do | 590,000 triangles more in every shadow for the shadow of a grave's mound |

### The light is found by the film, and so are the measures

The moon's and the sky's strength in the code (`MoonIntensity`, `SkyIntensity`) are the dungeons' light times the drawing's
0.92 and 1.7, and **nobody has seen what they give**. `Cataclysm.VillageFilm <folder> [seed]` therefore reads its own picture
of the open place and scales both until the floor where the moon falls is 60 to 72 of 255, says the scale ("VILLAGE LIGHT"),
and takes every picture at it. The scale it ends with belongs into the two constants afterwards. The floor's lightness is read
at points of walked ground that nothing stands on; "where the moon falls" is the value three points in four are darker than,
"at its darkest" the value one point in twenty is darker than. The film then says the triangles in each view, what the view
with the most of them costs with everything and without the mist, the tufts or the pieces, and what the walk costs
("VILLAGE COST", "VILLAGE MEMORY"). `python tools/village_film.py <root> <folder> 41 --lava` says the lava islands' cost and
memory the same way, for the same turn.

### What the first run in the engine measured (2026-12-30, commit `6975bbd50`, the machine turn `village-1`)

The land, the order, houses, chapel, churchyard, coffins, frost, moonlight and shadows stand in the game as drawn. One of the 30
tests the turn ran failed, for a fault of the test (it asked for a word in a material's name, not for its class).

| What | Measured |
|---|---|
| The light | The code's strength gave a floor of 124.6 of 255 where the moon falls; 0.529 times gave 58.5; **0.728 times gave 70.9**, which is as ordered. Moon 2.365, sky 10.26 |
| Triangles | 3,011,880 on the floor; 1,515,032 in the view of the whole; in the game's views 33,918 (gallows) to 110,788 (the chapel's court) |
| Darkest walked ground | 31.5 of 255 in the churchyard, 21.1 in the court, 21.8 in the open place: under the 40 that is ordered |
| The walk into the churchyard | 7.1 ms a frame (the slowest in a hundred 8.2), 6.8 ms on the graphics card (7.7), 1.6 ms on the game thread; 2,804 frames in 20 s |
| The view with the most triangles (court) | 7.1 ms on the graphics card with everything, 5.3 without the pieces, 7.9 without tufts and stones. "Without the mist" read 10.5 and **cannot be right**: the states were measured once each, one after the other. Next time each state in turn, three rounds, the middle value |
| The lava islands, same turn, same machine | 7.1 to 7.2 ms on the graphics card, 3.1 to 3.4 ms on the game thread. **A floor of the village costs about what a lava floor costs** |
| Memory | 3,971 MB used with the village standing, 4,299 MB at most |
| Making the floor | **1,252 ms in one piece on the game thread.** For the second part: a trip between levels already is a save and a load, and that second can lie inside it; or the land's 64 parts and the pieces are raised over several frames. Not decided |
| What is made for it | 142 models, 24 materials, 44 pictures, 123 MB in `game/Content/Models/Village`: **not committed**; they go in once, after the second run |

**The first floor's ground held 2 points a metre** (the land's own grid, a point every 50 cm; the layers `cold`, `lee` and `dry`
one a metre), so where frost, mud and wear lie was known in steps of half a metre and a metre. Its 14 pictures held 200 to 320
points a metre as baked (`village_surfaces.PICTURES`), the road's 100. The player's screen shows about 160 points a metre at the
camera's distance. What lay under 160 is the blur the owner's eye found: frost in half-metre steps, a smooth road, and a floor
whose blades came from a picture of chance and not from drawn blades.

### From formula to picture: the small scene (2026-12-30, after the first run)

Twelve faults were seen from the player's camera (trees as folded boards, tufts as black thorns, ice as spilled milk, a light
with no lamp, a blurred floor, blue shade). They were first drawn anew on a small sheet in Blender
(`tools/models/village_small_sheet.py`: a tree, grass on earth and on frost, a road with ruts and ice, a lantern, boards), which
was accepted with eight points. Then, before the whole village is raised again:

- `tools/models/village_small_bake.py` bakes the sheet's own surfaces into pictures that come again: matted grass, frosted
  grass (3 m, 683 points a metre), bare earth, bark, old wood (2 m, 512 a metre), ice (1 m), a tuft's card of seven painted
  blades, and the road's ruts as a picture of slopes on a strip of 4 by 8 m at 256 points a metre. It writes every form as a
  file: three trees of 2,712 triangles (12 sides at the trunk, 8 at boughs down to 12 cm, thin twigs as strips), tufts of five
  to seven bent cards and 20 to 28 triangles, the lantern, boards, shavings, stones.
- `tools/generate_village_small.py` brings them into the game with materials that lay those same pictures: the floor by its
  place in the world in two lays of different size and turn, so that no tile is seen coming again, and frost where a picture of
  chance says it lies first; the road's strip with the floor's own look at its sides; cards lit from both sides whose surface
  looks up; ice that the road's own material draws where water stood in a rut.
- `Cataclysm.VillageSmall <folder> <list>` (`CataclysmVillageSmallFilm.cpp`) stands the five rows in the sandbox, where the
  village itself stands, each on an unseen block that carries, and takes a picture of each from near and from the player's own
  camera in every night the list names.
- `python tools/village_small.py <root> <the bake's folder> <folder> --drawn <the sheet's pictures>` runs both and lays the
  game's pictures beside the drawing's, with the colour of each: aimed at are lit dry grass (78, 72, 62), earth (66, 62, 57),
  lit frost (92, 96, 100), shade with blue 1.0 to 1.15 times its red and never under 40.

**The first run of the small scene (2026-12-30, commit `b10c471e8`, the machine turn `village-small-1`)** showed that the way
works: the baked surfaces hold in the game. Accepted were the tree, the straw tufts, frost and grass, the wood's grain, the ruts'
depth and the lantern's model. Seven things were not, and what was changed for each is not yet seen in the engine:

| What the run showed | What was changed |
|---|---|
| Nothing carried the body: it fell 8 to 13 m, and the five pictures from the player's camera showed another place | An unseen block under every row; a picture from the player's camera is taken only when the body stands within 5 cm of where it was put, else the run fails |
| The light was nearly day and blue: lit frost (168, 183, 202), a tree's shade on frost (89, 124, 163), blue 1.8 times red | The night by the sum below, and every picture in three nights (the sum's, a quarter darker, a quarter lighter) |
| A white zigzag line round the ice | No form of ice any more. The strip's masks say where water stood (the line on which the ground is as high as the water), thinning out over the last 4 cm; the mud darkens as wet mud, then the ice's picture comes in, so milky places and cracks lie inside. Cracks half as bright |
| Clods with flat tops and hard edges, all of one size, strewn evenly | 150 round lumps of 0.5 to 3 cm, nine in ten in groups on the shoulders of the two deep ruts; the height is smoothed over 1.2 cm before its slopes are made; a third as many stones |
| Boards in the floor | Every face of a board looked inward, so the game drew its underside; they look outward now, and every board lies above the floor |
| A second image round some tufts | A camera cut at every jump, and 240 frames before a picture instead of 150 |
| The bars' shadows hard wedges | See below |

**The night's sum.** Both levels the game plays in, the sandbox and `L_Dungeon`, hold the same three things: one light that falls
from one side, one sky of air that this light lights (the blue horizon of the first run's tree picture; the player's camera looks
down and never sees it), and one sky light that is a picture of that sky, taken as the game runs. So a weaker moon makes the sky's
light weaker by the same share. The first run had the moon at 2.366 of colour (0.86, 0.93, 1.0) and the sky at 10.26 of colour
(0.72, 0.84, 1.0). On level frost, whose picture is 0.30 of full white, the game showed 0.39, 0.47, 0.59 in the moon and 0.10,
0.20, 0.36 in shade (red, green, blue, as light and not as a screen's number): the sky alone gave 0.33, 0.67, 1.21 times a
surface's own colour, the moon 0.97, 0.91, 0.77 more. Lit dry grass is ordered at (78, 72, 62) and its picture is (109, 102,
90), so moon and sky together are to give 0.46 times a surface's own colour, the same in red, green and blue. With the moon at
0.22 of what it gave, the sky has to give 0.25, 0.26, 0.29: **the moon 0.52, the sky 25.1 of colour (1.0, 0.605, 0.446)**, which
takes the sky's blue away. Shade is then 0.55 of lit ground and 1.18 times as blue as red as light, about 1.08 on a screen.
What the sum cannot know is what the game's film curve makes of a darker light, which is why three nights are taken. Under one
light the three colours aimed at do not all fit the pictures as they are: frost comes out about (107, 107, 106) where (92, 96,
100) is ordered, and the road's earth is made 1.5 times lighter in its material to reach (66, 62, 57).

**The lantern.** At strength 31 the first run showed 0.146 more than the night on the floor 1 m away; 110 of 255 under the new
night needs 0.096 more, so the strength is 20.5 (reach 3.5 m, the curve's power 3). **This project's shadows have one hardness
at every distance**: virtual shadow maps are off (`r.Shadow.Virtual.Enable` is 0 by the engine's default and no configuration
file sets it), and a point light's shadow of the older kind takes no account of the light's size. So the flame's size of 2 cm is
set, but the bars' shades are painted into the light itself by a light function (`M_Small_Bars`): each shade is as many degrees
wide at every distance, 0.03 to 0.30 of a radian from the bar, which is narrow at the lantern's foot and wide and soft far out,
and takes 0.6 of the light at its middle. The lamp casts no shadow; the lantern's iron still casts the moon's.

## How a floor is made (`tools/models/village_plan.py`, numbers only, no Blender)

A floor is a grid of 4 m cells, as every floor of the game. The camera looks along +X, 60 degrees down, and never turns; the city lies at -X.

**A village, and in it places where something happened** (the coordinator's orders of 2026-12-30, steps B3, B5, B6 and B7). Closed
gardens with streets between them were not accepted; a mound of islands 8 to 12 m apart with a thing every 12 m read as an empty
field; the quarter of step B3, full of things, fell short beside the December pictures because its things lay about by chance: a
lid, four bones, a sheet. In December each picture is a place where something happened: rows of dug-up graves, the coffin maker's
yard, the table before the house. So a floor is built of SCENES (step B5). And the floors of step B6, built of scenes, were good
view by view and nothing as a whole: so a floor has THE ORDER OF A VILLAGE (step B7, the section after this one).

1. **No streets.** Everything inside the outline is walked, except islands. The outline is made as large as gives 620 to 820 walked
   cells (730 to 800 are aimed at).
2. **Gaps.** 8 m (2 cells) between islands as a rule. About half the islands are thrown with only 4 m to their neighbour, a lane, and
   only where the ground stays one piece without it: a lane is never the only way and never ends blind (`one_piece`, `narrow`). On twenty
   floors of `mound` 17 to 48 cells lie in lanes one cell wide, 2 to 6% of the walked ground; many more gaps of 4 m are corner to corner. Two to four open places are kept free for a fight (step B7, below).
3. **Five outlines**, `end`, `mound`, `side`, `hamlets`, `wood`; two floors that follow each other never have the same
   (`outline_of`). All five were drawn whole in steps B6 and B7. The chapel stands at the far end (`end`, `hamlets`), on its mound in the
   middle across (`mound`), at the side (`side`) or beside the wood (`wood`): `CHAPELS`.
4. **Scenes, not single things** (`tools/models/village_scenes.py`). A scene is a small place of 6 to 21 m that people arranged, with
   its own ground, its own little things and one reason. It is composed once by hand in code, in the screen's own terms (`a` to the
   right, `b` away from the camera), and the plan sets it down WHOLE, turned and mirrored. Only what a hand set down lies up to 10 cm
   and 5 degrees off its place each time (`HAND`), so that no coffin lies twice alike. Eleven kinds in 74 variants.

   **Nothing comes back in one walk** (step B6; the owner once called our floors "very... samey"). The same variant stands **three
   times on a floor at the most** (`MOST_SAME`; a long table in the open twice and each place of bones once, `Scene.most`) and **never twice within 45 m** (`SAME_VARIANT_APART`), wherever it stands; the plan always takes the variant of
   which the floor has the fewest (`Maker.variant`). A floor has 55 to 75 scenes since step B7 (58 to 66 on twenty floors; 114 to 127
   in step B6) and uses 41 to 52 of the 74.

   | Kind | Variants, and where | What |
   |---|---|---|
   | graves | 6 fields of 9 to 15 graves in two or three ranks, three quarters dug up, all inside the churchyard's wall (four or five a floor); 9 on the walked ground (three a floor at the most, step B7) | earth heaped beside each pit, lids, a spade in a heap, coffins waiting; at the wayside two to five old graves; three that were fenced; a child's grave with the cradle beside it; one marked out and never dug; one filled in again; stones pulled and leaned together |
   | fresh | 1 field outside the churchyard's wall (one a floor, step B7) | nine fresh graves in ranks with crosses of wood, because the churchyard was full |
   | yard | 3 islands under the beam frame (one a floor); 6 on the walked ground, each the trestles of a coffin maker | planks, finished, half-finished and small coffins, lids only, the stock of boards, shavings |
   | table | 4 before a house; 7 in the open | table with bowls, bench, the door off its hinges, a cradle; a wake; what a house held, carried out; washing; a door laid down as a bier |
   | bones | 2 straight stacks at a house's wall (one a floor); 5 in the open. **Five places a floor at the most, each another form** (`MOST_BONES`): step B5 had eight stacks, every one a straight wall, in 22 scenes of bones | at a dry wall, sorted with a half-built row of skulls, a heap thrown down, a stack that slid, one under linen |
   | cart | 3 at the road or a track (five a floor at most); 9 in the open without a cart; 3 before a door | the cart with its coffins slid off, tipped, being unloaded; coffins in a row, stacked, opened, children's, lids off, roped to be lowered, dropped and burst, on two crates, beside a broken wheel; a coffin on benches before a door, a door shut with a cross |
   | well | 4 on the walked ground (two a floor, each in the middle of a group of houses) | rope, buckets, a sheet of ice where water was spilt, washing, one that went dry |
   | steps | 2 before the chapel's door (one a floor) | coffins waiting in two rows, the path between them free |
   | burnt | 2 at the village's edge (one a floor at most) | charred posts, buckets, soot on the ground |
   | gallows | 4 on the walked ground (one a floor at most) | crosses of wood beside it, a coffin set down under it, a fence |
   | lot | 4 behind a house | the washing still on its line over coffins; planks under a thorn hedge; a cradle; trestles |

   **Nothing that people left lies outside a scene** (`faults`: "belongs to no scene", "lies outside its scene"). What belongs to
   none is a line of fence, wall or thorn, the bell, the two candle lights, the feet of the dead on the ways,
   and at most sixteen lone trees a floor on the walked ground (old stones stand only in the churchyard since step B7).
   - **Islands** (blocked cells): houses, the chapel, the pond, and the scenes that are islands: the fields of graves and the old
     rows of the ONE churchyard with its wall, the field of fresh graves outside it, and the one coffin makers' yard. A field's
     island is its scene's own ground.
   - **On the walked ground** a scene is ONE thing to go round: what stands in it stands in one box (`solid`), what lies flat may lie
     round it. 8 m from the next, middle to middle, 2.5 m of walked ground between two boxes and free along one long side, 16 m from
     the next of its kind and 45 m from the same variant; none in a lane, on the road or on a track. **A place for a fight is
     open in its middle**: a small scene (what stands in it at most 5.4 m long and 3.8 m wide) may lie wholly in the place's outer
     4 m, two to a place (`SMALL_SCENE`, `RIM`, `RIM_SCENES`, `at_rim`). Since step B7 a scene stands where people would have
     done that, and no longer where the most views hold none yet (below).
   - **At a house**: before its door wall a table or bones (a strip of 3.6 m belongs to the house's island for it; what would stand
     past a short house's island is left out, never moved), behind its far wall a lot.
5. **A house's island**: the cells its box touches, the cells its roof hides, and 4 m behind its far wall for low things, so nobody
   who walks beyond it is hidden by its roof. The door looks to the camera, turned 4 to 28 degrees, never two alike.
6. **Houses at the edge** stand outside the walked ground at the far side and the flanks, door to the village, each turned up to 24
   degrees its own way, **in rows of two to five** (step B7), 10.5 to 13 m from one to the next, and 26 to 40 m between two rows with
   trees, a fence, a hedge or a dry wall there: no closed row like teeth. One house a floor may have burnt down (`house_burnt`: its
   footing, charred posts, what fell in).
7. **Trees** are dead and grey. The grown ones of step B7 are told below; the thin ones (27 to 44 cm thick at a man's breast, four
   roots, `pieces.THICK`) stand only in the wood of the outline `wood` and as undergrowth. The moon of this world stands 38 degrees
   over the horizon (step B6: 36 to 40): a metre of height throws 1.28 m of shadow (1.14 m toward the camera, 0.59 m to the right),
   so a house's shadow no longer fills a view.
8. **The road** runs from the village's gate through the churchyard's gate to the stairs in the chapel and on to the farthest cell
   (it is two lines for the ground, so that the second one's ruts end where it runs beside the first). No line runs dead straight:
   it wanders by up to a metre. **Between the scenes the ground tells how people went** (`set_ways`): from where a scene of work
   opens (`WORK`: the makers' yard, graves, the fresh field, a well; every scene in step B6) a foot path to the nearest point of
   the road or a track, when that is 3 to 45 m away, with bare feet every 5 m. The furrow of dragged coffins of step B6 is gone
   (2026-12-30): from above it lay as a narrow brown ribbon.
9. **Checked.** `faults(plan)` names every rule a floor breaks; `make` tries again, at most 60 times.
   `python tools/models/village_plan.py many 200`, on 2026-12-30 after the six corrections: 200 floors, every rule kept by each; attempts thrown away: most 17, on average 1.95; outlines wood 38, side 37, hamlets 48, mound 47, end 30; walked cells 633 to 805; 1,095 s; views that hold something built or grown: 75% to 94%, in the middle 85%, and no floor has fewer than three of four; a good part of a scene lies in 29% to 44% of the views, in the middle 37%. Thrown away most often because the churchyard found no place or the chapel no way to it (244 times), for a field of graves (60), for the number of graves in the churchyard's fields (29), a lane that is the only way to a part of the floor (19). Three guard proofs of the corrections, each failed with the break in and passed with it out: the old graves stand in rows (`test_one_churchyard_holds_the_chapel_and_its_graves_in_rows_behind_a_wall_with_a_gate`), a piece of dry wall that stands alone becomes a piece of fence (`test_a_scene_is_set_down_whole_and_nothing_that_people_left_lies_outside_one`), the lane's churned band is 2.5 to 3.5 m wide (`test_no_track_runs_dead_straight_and_the_roads_edge_frays`).
   Before the corrections (step B7): 200 floors, every rule kept by each; attempts thrown away: most 12, on average 1.14; outlines wood 38, side 37, hamlets 48, mound 47, end 30; walked cells 645 to 808; views that hold something built or grown: 78% to 95%, in the middle 87%, and no floor has fewer than three of four; a good part of a scene lies in 28% to 45% of the views, in the middle 36%. Thrown away most often because the churchyard found no place or the chapel no way to it (174 times), for a lane that is the only way to a part of the floor (16), a house's island that cannot be walked round (10), island cells in which nothing stands (7).

## The order of a village (step B7: `Maker.islands`, `churchyard`, `group_at`, `rounds`)

The floors of step B6 were good view by view and nothing as a whole: a chapel, 28 houses, nine small fields of graves and 120
scenes at even distances, because "three of four views hold a scene" can only be met by strewing evenly. The order of step B7 took
that rule back, and quotes the owner on another floor, in December: "they feel very... samey? Idk how to explain it. Like
unnatural. I want dungeons to feel like actual environments and spaces you'd discover in some high fantasy world." A floor is laid
out in this order, each thing as near to those before it as it can stand:

1. **ONE churchyard** (`churchyard`, `church_wall`). The chapel stands at its back. To each side of the chapel lies a strip full of
   graves from the chapel's wall to the churchyard's: four or five fields of 8 to 16 graves in ranks, three quarters dug up, coffins
   and earth beside them, and **all the rest of the yard is its old rows** (corrected 2026-12-30: the hedges and pieces of fence between the fields read as
   vegetable beds and are gone): two graves in every cell, 2 m apart, row behind row every 4 m, 15 of 100 left out, each a stone or
   a cross with its bed sunk 10 cm before it, dark and without frost. 45 to 70 graves in the fields (47 to 51 on ten floors) and 99
   to 196 old ones. **The order's "45 to 70" cannot fill a yard of 72 by 76 m**: that is one grave on 70 square metres, and the yard
   stayed a frosted field; the old graves are 72 to 396 triangles each. One or two trees stand in it. Before the chapel's door a court,
   which is one of the floor's open places. Round all of it a low stone wall, a piece of 4 m in every cell: `wall_3` and `wall_4`
   (104 and 98 cm high), and `wall_5`, fallen in to about 70 cm, for one piece in seven and for each that ends at an opening. **The
   gate** is two cells wide before the door, **the road runs through it**, and the wall has one gap more into the court. **One
   field of fresh graves** lies outside the wall, 8 to 12 m from it. No other field of graves: three scenes of single graves a floor
   may stand at a house or by the road. **The churchyard is the one thing on a floor that is not walked round: it is entered.** Its
   fields, old rows and wall are islands that touch (`CHURCHYARD`); of its ground only the court is walked.
2. **Houses in groups** (`group_at`): two to four groups of three to six houses, their middles 48 m apart and more, no house
   farther than 26 m from its group's middle. Three groups of five have a yard of 8 by 12 m in their middle, which stays open. A
   house stands side by side with another of its group seven times of ten (their islands against each other: a row along the
   way), else across a lane of 4 m or 8 m off; 35 of 100 stand with the gable to the camera. One house stands alone, the makers',
   beside the makers' yard, where the way to the churchyard's gate begins. On twenty floors: 2 to 4 groups (2 on the middle floor)
   of 3 to 5 houses, one house alone, 20 to 34 houses with the 12 to 24 of the rim.
3. **A side track** leaves the road into every group and to the makers' yard (26 cells long at the most) and to every fifth door
   besides (14 cells); it joins the nearest way that is laid already, crosses none and runs beside none, and its ruts fade 2 to 5 m
   before another line's.
4. **Open ground between the groups**: the court before the chapel's door (16 to 32 m a side) and one to three places of 20 to
   28 m, 36 m apart middle to middle, 4 m from every island. Nothing to go round stands in their middle and two small scenes at the
   most at their rim; `faults` names a place that is not open.
5. **Scenes where people would have done that** (`rounds`): carts at the road, a well in the middle of a group, the gallows where
   the ground is widest, a small scene at one or two sides of an open place, the makers' yard as one place with much in it
   (trestles, planks and waiting coffins round its shed), the coffins that waited before the churchyard's gate, the bones that
   came out of the old graves at the fresh ones, in every group what its houses held, and before and behind the houses their
   tables and lots. None stands in the churchyard, whose ways stay free. The coil of rope lies four times a floor at the most
   (`MOST_ROPES`; it lay in nine of the fifteen views of step B6).
6. **Grown dead trees** (`grown`, `trees_outside`, `trees_in`, `green`; pieces `tree_5` to `tree_8`): the light tree with its
   boughs round one split further and its twigs split once more, as December's; 1,980 triangles (564 from afar), 50 to 67 cm
   through at a man's breast and 9 to 14 m high at the sizes 0.71 to 0.93 it is set down at, five roots, no bough lower than level.
   **Corrected 2026-12-30** (they stood as thin sticks): the trunk forks at two thirds of its height and its boughs leave it in
   its upper third, its twigs split in threes and are half as wide again; 2,304 triangles, 70 to 77 cm through and 8.4 to 11.8 m
   high at the sizes 0.84 to 0.92. 110 to 200 a floor (157 to 185 on ten): **a belt two to three deep 5 to 17 m behind the rim**,
   5.5 m apart, so that the floor's edge is never seen as a line; one or two in the churchyard; one behind a house in five; up to
   four along the road and up to four on the green (10 or 11 inside the village on ten floors). Beside a grown tree of the ring stand none, one or two thin ones, 0.35 to 0.6 of their size, as
   undergrowth. **No view from an open place holds more than two grown trees** (`MOST_IN_VIEW`, their trunks 4 m round the picture
   counted; `faults` names it). **The land breaks off behind the ring** (`village_land.BRINK_AT`: 18 to 27 m outside the floor,
   measured from the floor with its islands and no longer from the walked ground): before, the ring stood on the fall, sunk to its
   crowns, and behind the churchyard the land fell at the wall.

**Three of four views hold something BUILT OR GROWN** (`built`, `built_views`, `picture_faults`): a house, the chapel, a wall, a
fence, a hedge, a grown tree, a gravestone, the churchyard, the road or a track, a cart, or a good part of a scene, in what the
camera shows of level ground. It is counted and told, and `make` throws no floor away for it. On twenty floors (four of each
outline) 76.8 to 94.6% of the views, on the middle floor 87.3%, none under three of four; a good part of a scene lies in 33.6 to
43.5% of them.

## The measure of steps B5, B6 and B7: December's own scene, drawn from the game's camera (`tools/models/village_december.py`)

The December pictures were taken from 9.6 and 11.2 m in 16:9; the game's camera hangs 8 m away on a screen of 2560 by 1080. So ONE
camera draws both. `village_december.py` draws the look sample's scene (seed 7) from the game's camera at eight places by chance in
its built part (choice 71: no place in a house, the shed, the well or an open grave); `village_draw.py` draws the quarter of `mound`
(seed 21, 76 m a side) at eight walked cells by chance (choice 6 in steps B6 and B7, 53 in step B5, each fixed before drawing). One
sheet, December's eight on the left and each picture named: `C:/f2_shots/sheets/village_b7_beside_december.jpg` (step B6:
`village_scenes_beside_december.jpg`). It is good when a stranger cannot say which side is which.

**The picture rule of steps B5 and B6** (`scene_views`): a view holds a good part of a scene when half of the scene's things or six
of them lie in what the camera shows of level ground. Step B6 asked three of four views and reached 71 to 83% over 200 seeds with
114 to 127 scenes a floor. **Step B7 took that rule back** and asks something built or grown instead (above); `scene_views` is
still told.

## The two measures of the earlier steps (`tools/models/village_measure.py`, `village_reference.py`)

Both are read from the scene itself: a ray through every fourth point of the picture says whether it meets a standing thing, a hole
(ground in its own shadow, wheel ruts and footprints left out), a shadow on lit ground, or lit ground. The player is left out.

| | thing, hole or shadow | lit ground's brightness | its spread at 1.5 m |
|---|---|---|---|
| The owner's picture 2 (road) | 46.8% (things 27.6, holes 1.7, shadows 17.4) | 78 of 255 | 12.3 |
| The owner's picture 4 (graves) | 38.9% (things 9.1, holes 4.2, shadows 25.6) | 77 | 15.0 |
| Asked of the views (step B3) | middle one 28%, worst tenth 12%; five different things in the middle view, two at the worst tenth | 72 to 80 | 12 in seven of eight views |
| A quarter of `mound`, seed 21 (76 m a side, with the chapel): eight views by chance (choice 31) | 15.8 to 57.8%, middle 22.4%; 4 to 8 different things, middle 6 | 65 to 83, middle 73.5 | 6.2 to 15.2; three of the eight reach 12, five reach 11.6 |
| The same quarter: forty cells by chance (choice 32), read without drawing | middle 21.4%, worst tenth 13.4%, least 9.8% | | |
| Tried, not kept: things to go round every 6 m and the moon at 27 degrees, the same forty readings on the first floor chance gave | middle 27.0%, worst tenth 11.1% | | |
| Before (step B2, not accepted): the whole `mound` with islands 8 to 12 m apart and a thing every 12 m | middle 8.4% of eight views, 11.0% of sixty cells | 71 to 82 | five of eight reach 12 |

**Two of the order's numbers do not go together with its others, measured.** (1) A middle view of 28% is not reached with things to go
round 8 to 10 m apart and the moon at 28 to 32 degrees: the fullest quarter of the floor gives 21 to 22% with both at their fuller
end, and 27% with things every 6 m and the moon at 27 degrees. The worst tenth (12%) and the number of different things are
reached. (2) A spread of 12 at 1.5 m is not reached in seven of eight views by a frost that is a fine dapple with soft edges: lumps
of 0.2 to 1 m even out inside a square of 1.5 m. With lumps of 4 m weighing most, four of eight views reached 12 and the ground read as
patches again. Proposed, a judgement and not derived: keep 8 m and 2.5 m for play, set trunks and old stones 6 m from the next thing,
the moon at 28 degrees, and ask a middle view of 24%; measure the spread at 0.75 m, or ask 10 at 1.5 m.

The plan's own estimate of that share (`shares`, `seen`) went out with step B5, with the single things it counted;
`village_measure.cast` still reads a drawn view, and `village_draw.py` prints for each view its share, the share of the picture a
tree's trunk and boughs cover (no more than 8% is asked) and whether a good part of a scene lies in it.

**The game must not draw the bark of a tree nearer than 5 to 6.2 m to its camera** (`village_measure.NOT_DRAWN`). The camera hangs 7.8 m
high, in the crown of every grown tree the player walks past, and the branches then cross the whole picture. The shadow stays. The
drawings and the measure do the same. Without it no grown tree can stand within about 12 m of walked ground.

## The land (`tools/models/village_land.py`, a point every 50 cm)

Level where one walks, to the very sides of the cells. An island's ground rolls a little (three tenths of the land outside), the land
outside rolls by half a metre with a bank or a ditch here and there, a pond 1.1 m deep with ice, under the chapel of `mound` its mound
(about 1.1 m: what 4 m of slope gives), and outside the village the brink: 18 to 27 m out the land falls 12 m into the
mist, behind the houses at the edge and behind the ring of grown trees (5 to 14 m out before step B7). Under a house, a shed, a cart, the well and an open grave it is level.

**Frost lies in large connected areas that follow the land** (step B7: `village_land.cold`, `Land.cold`; from above the patches
of 1.7 to 6 m of step B6 looked like a camouflage pattern). Every point of the land has a number: chance at 30 m and at 13 m (0.38
and 0.16 of it), the lee of houses, the chapel, walls and hedges out to 7 m (0.45), the hollows of the land (0.35 for 40 cm), the
side of a slope that looks away from the sun (0.30), the open places with the court (0.30); less 1.1 where the earth is bare: on
the road, the tracks and the ways, in a group's yard, at the scenes where people lived and worked (`LIVED`), 2 m round every open
grave and on fresh earth; and chance at 2.2 m for a ragged rim (0.11). The land is frosted where that number passes the value that
leaves **37 of 100 of the floor frosted** (`FROSTED`; the order: a third to two fifths; on twenty floors 37.0 to 37.3, counted on
the walked ground and its islands). Nine tenths of the frosted ground lie in areas of 80 square metres and more, a tenth at the
most in spots under 6 m across (tests). The drawing (`village_draw.ground_look`) tears the rim with two pictures (lumps of 10 and
of 2 cm, 0.34; the frost's own, 0.26; and since 2026-12-30 the picture `which` read 2.7, 4.3 and 1.3 m wide, by 0.12, 0.12 and
0.10, which breaks the rim into small isles), adds the lee of single things (`Land.lee`, 0.12) and takes frost away where feet wore the
ground (`Land.worn`: the road 0.9, a foot path of a metre 0.7, before every door), under the eaves and on the backs of
the land outside (`Land.dry`), on fresh earth and round what burnt. The frosted earth is the picture `earth_a`, the bare earth
`earth_b` (5 parts frost of 100), mixed 38 to 100 with a dark olive brown because this world's sky is bluer than December's; both
are baked from December's own ground formula (`village_bake.MAKERS`). A scene brings its own marks (`Land` reads `plan.marks`):
ground trodden round a table, bare earth on a grave that was never opened, soot round the burnt house, a sheet of ice at the
well. Earth is heaped a hand high on every shut grave of a field, but not against the chapel's wall.

**December's fine stones and tufts lie on the earth** (step B7: `village_land.stones`, `tufts`): 0.83 stones a square metre, as
December's 9,000 on 102 by 106 m, their sizes from December's own numbers (1.2 to 17 cm, most under 4), half in the earth; 12
triangles under 7 cm and 48 above; 1,300 to 2,200 triangles of them in each of the quarter's eight views. Its small dents are in the earth's pictures.

**New wood is pale, old wood is grey** (step B6). Coffins, lids, the makers' planks, boards and stacks have the picture `coffin`
(0.13 to 0.40 of light, where it was 0.04 to 0.135) and take little frost (0.22); fences, benches, trestles, houses stay `boards`.
A coffin is as light as the frost beside it, so it is the first thing seen in a view that has one.

**What stands in a shadow can still be read** (step B6: the floor there at least 40 of 100 of the lit floor). The moon shines 0.92
times and the sky 1.7 times as strong as in the walled dungeons (`MOON_MORE`, `SKY_MORE`). Measured in the eight views of the quarter: the floor in shadow is shown at 44 to 70 of 100 of the lit floor, and as light at 20 to 52 of 100; December's own pictures show it at 23 and 46 of 100 at the two places measured.

**The road is flat trodden earth** (`village_surfaces.road`, `ROAD_LUMPY`): half of December's clods, ruts up to 7 cm deep with ice
in the deepest, and its own picture is shown only in the ruts and on their crumbled edges (the picture's third number); between
them the ground is the ground. Its edge is lost in the frost over 2.4 m, and a side track's ruts fade 2 to 5 m before they meet the road.
Since step B7 a line's ruts fade 2 to 5 m before ANY other line's, and they end a metre before the border where one line's place
in the road's picture meets another's or meets ground that has none (`village_land.lanes`): across such a border the whole picture
was drawn squeezed into half a metre, as a thin line in steps. About 1,600 squares of the grid on a floor had that; a handful are
left, at tight bends (tests). Every point near a line has that line's place, also where the line has no ruts.

## The rules, and what keeps each

| Rule | How it is kept | Checked by |
|---|---|---|
| Open ground, islands 8 m apart as a rule | an island keeps 2 cells from every other, or 1 cell where the ground stays one piece without that lane | `faults`, tests |
| A lane of 4 m is never the only way | without its lanes the walked ground is one piece; a lane has walked ground at both ends | `one_piece`, `narrow`, `faults`, tests, guard proof |
| Two to four open places: the court and places of 20 to 28 m | kept free before anything is set down; nothing in their middle, two small scenes at most in their outer 4 m | `in_place`, `at_rim`, `faults`, tests |
| One churchyard behind a wall, the road through its gate | the chapel, 45 to 70 graves in four or five fields, the old rows and the wall are one place; one fresh field outside; no other field | `churchyard`, `faults`, tests, guard proof |
| Houses in groups | two to four groups of three to six, two houses alone at the most; the rim in rows of two to five | `group_at`, `faults`, tests |
| Roofs never hide player or enemy | the ground a roof hides (height x tan 30) holds no walked cell, for houses, sheds and the chapel; 4 m behind a house belong to its island | `hidden`, `behind`, `faults` |
| Scenes on the walked ground | each ONE thing to go round: 8 m apart, 2.5 m between two boxes and free along one side, 16 m from the next of its kind, none in a lane; nothing else stands on walked ground | `free_side`, `between`, `faults`, tests, guard proof |
| Nothing comes back in one walk | the same variant three times a floor at the most and never within 45 m; five places of bones at the most, each another form | `Maker.variant`, `faults`, tests, guard proof |
| A scene is whole | every thing lies where the scene has it (10 cm, 5 degrees), none outside its ground; nothing people left belongs to no scene; what lies flat is no higher than 25 cm | `faults`, tests, guard proof |
| Grown trees | 110 to 200 a floor in a belt behind the rim, one or two in the churchyard, two at the most in a view of an open place; thin ones only in the wood and as undergrowth; the belt stands on land | `faults`, tests, guard proof |
| Nothing looks copied | no two houses of one make within 30 m and no two turned alike; every gravestone and coffin has its own turn | `faults`, tests |
| Open graves stop walking | their cells are not walked; shots and leaps go over (the game's pit) | tests |
| As many enemies as a hall | 620 to 820 walked cells x 0.24, the game's own number | tests |
| One lit window in the dungeon | `lit_floor(seed, floors)` names the floor; one model has the window, its door toward the camera | tests |
| Something built or grown in the picture | counted and told, not kept: three of four views asked | `built_views`, `picture_faults`, tests |
| Frost behind what stands, none under the eaves | `Land.lee` is shifted to the lit side of a thing; `Land.dry` under eaves and on the backs of the land | tests |
| Frost in large areas on 37 of 100 of the floor; roads, yards and the ground round open graves bare | `Land.cold` | tests, guard proof |

## Pieces (`tools/models/village_pieces.py`), each a model of its own with its origin on the ground

135 pieces, 418,642 triangles together: `python tools/models/village_pieces.py` lists them. They are the look sample's models, made light (next
section), taken apart. Thirteen houses (chimney, prop, fallen in, barn door, roof half gone, small; two makes each and the lit one) of 7,728
to 16,378 triangles and the burnt one; three sheds (4,432 to 9,246); two carts (2,340 and 3,024); the well (1,204); the chapel (68,784,
where it was 124,428: a stone without the face it lies on and without the face others lie on, the mortar behind it two faces); four trees of 984 with their roots and a lighter step of 312; gravestones
72 to 396; six open graves with their strip of ground in points of 12.5 cm (2,772 to about 3,300; 5,400 before step B6); coffins 240 to 822;
fences 60 to 84; four straight stacks of bones (12,000 to 17,500); walls, washing line, trestles, crate, spade, bucket, skulls, nine makes
of loose bones, two cloths, three trails of bare feet (marks of two triangles), and the fourteen lying pieces of step B3 (rails, planks,
boards, stakes, stones, roots, a wheel, rope, straw). With the scenes: the gallows (232), three crosses of wood (24), grave candles
(160), a bench (60), a door leaning and a door lying (84), two heaps of shavings (1,104 and 1,344). **New with step B6**: four bones
that are no straight wall (a heap 5,836, a fallen stack 6,996, one under linen 5,316, one with a half-built row of skulls 6,540), two
stacks of new planks (480 and 228), two small coffins (336 and 304), and

- **the thorn hedge** (`hedge_1`, `_2`, 3,016 and 3,192): a low broken body of dry wood in clumps of 60 to 90 cm, 4 m long, and
  about a hundred thin stiff branches that arch out of it; nothing higher than 46 cm, no wire.

**New with step B7**: four grown trees (`tree_5` to `_8`, 1,980 triangles, 564 from afar) and three pieces of the churchyard's wall
(`wall_3` to `_5`, 1,560 to 1,824).

## Surfaces as pictures that come again (`village_bake.py`, `village_surfaces.py`)

Each surface of the look sample is drawn once on a level sheet (colour, roughness, slopes), made to come again without a seam, and its height
read back from its slopes. Fourteen pictures, none over 2048 points, 4 to 8 m wide: two frosted earths (8 m and 6.4 m, mixed by a third
picture of 51.2 m so that neither is seen to come again), trodden earth, dug earth, the road (5.12 x 20.48 m: ruts, clods, and ice in the
deepest ruts that is smooth and dark so that the moon glints in it), boards, roof shakes, coffin boards, field stone, chapel stone,
gravestone, bark (dead grey wood: long fine grooves, one tone), bone, cloth. Since step B6 the second earth is bare (5 parts frost of
100) and the coffin boards are pale new wood. Frost on what looks up comes from one picture of 8 m; where the
land's frost is thick and how its rim is torn are the two numbers of a second (`which.png`). A piece's points carry its own tone, and every piece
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
| The chapel's masonry | 1.5 million | a box for each stone, 68,784 with roof and spire (124,428 before step B6) | |
| A tree | 13,644 | 888: trunk and boughs round, twigs as strips; 312 farther than 25 m | |
| The road | ground of 1.1 cm: clods, ruts, water, prints as shapes | level ground and the road's picture | |
| A footprint, a handprint | pressed into the ground | a mark of 2 triangles with a picture of its depth | |

In the view of picture 2 (the game's camera, 9.6 m) that was 108,356 triangles in place of 2,665,502.

## Triangles in one view (`python tools/models/village_land.py <seed> <floor> <outline>`)

Counted from the middle of every walked cell, a piece whole as soon as its box touches the picture, as an engine culls; tufts within 30 m;
the fine stones; the ground in pieces of 16 m with a point every metre. **The fullest view may have 120,000 and a view of dug-up
graves 70,000** (step B6); the engine's own coarser steps come later. Measured on twenty floors of step B7 (four of each outline):
the fullest view 48,648 to 117,286, on the middle floor 60,934 (it holds the chapel, 68,784); the middle view 14,886 to 21,814; the
fullest view of dug-up graves without the chapel 56,804 at the most. No stack of bones stands within 26 m of the chapel
(`BONES_OFF_CHAPEL`).

## Shared

- **With the lava islands:** the longest side of 75 cells (the walked cells are 620 to 820 here, 850 to 1050 there), land that is level where one walks, and the way the
  editor imports pieces and textures (`generate_lava_islands.py`).
- **With the Void's town:** blocks, ways in loops, houses turned, a chapel that holds the stairs. The village cuts its blocks another way, so
  stage 2 writes `FCataclysmVillageMaker` beside `FCataclysmTownMaker`.
- **With every open place:** `ACataclysmOpenGround` (what may stand between camera and walked ground), `OpenAPlace`, the pit obstacle.

## Numbers chosen, and why

Cells walked 620 to 820: the order's (the Void's town goes down to 600); 0.24 enemies a cell: the game's. Islands 2 cells apart, or 1
in a lane: the order's 8 m and 4 m, and cells are 4 m. Half the islands are tried as a lane (`LANES`), and a try that would cut the ground
in two falls back to 8 m. Behind a house 4 m: the order's. Houses turned 4 to 28 degrees: turned enough to be no grid, and the door
still looks to the camera. Stairs at least 16 steps from the gate. 18 to 42 houses, 7 of them at least on islands (step B7: houses stand in groups; 26 and 10 before). Trunks and old
stones 6 m from the next thing: accepted with step B3. The mound's slope 4 m: one
cell. Not drawn nearer than 5 to 6.2 m: the player is 8 m from the camera, and nothing lower than 2.5 m is nearer than 6.2 m. Mud
before a door 2.4 by 1.5 m: a door's width and a step. The picture 3.1, 5.1, 7.0, 11.5 m: what the camera's arm of 8 m shows of
level ground.

**Chosen with the scenes (step B5), each a judgement and not derived.** Groups of graves **six to nine of 11 or 12 graves** (the
order: rows of 8 to 14; nine to eleven groups before): an island that holds a whole scene of two or three ranks is twice as large
as the old groups, and no more found room beside the houses. Three quarters of a group dug up: December's picture. A strip of 3.6 m
before a house's door wall belongs to its island: the scenes before a house are that deep. Two yards, three wells, seven carts at the
road and one gallows a floor: a village has few of each; the gallows is the order's. Scenes of one kind 16 m apart: at 22 m none to
four views in a hundred fewer held a scene. Twelve lone things at most: "lone things only few". A hand's breadth of 5 cm and 2.5
degrees, twice that at most. Bare feet every 5 m of a way: seen in most views, covering none. A foot path 0.7 as worn as the road's 0.9, a metre wide: the worn share of the walked ground is 0.24 to 0.28 so, where it was 0.35. Trees 0.72 to 1.06 of a trunk 38 cm thick: the order's 25 to 45 cm. Half of December's clods on the road: flat, not
coarse. Half of a scene's things or six of them count as a good part: fewer is a lid and four bones again.

**Chosen with the six corrections of 2026-12-30, each a judgement and not derived; they hold over step B7's where the two differ.**
*Churchyard*: two old graves in a cell, 2 m apart, 15 of 100 left out (`OLD_LEFT_OUT`): a row with gaps, as old rows have; 60 to 300
of them (`OLD_GRAVES`: ten floors had 99 to 196, the range leaves room for a small and a large yard); a bed sunk 10 cm and all of
it bare earth, darkened above 0.45 of that (`SUNK`, `SUNK_DARK`: at 0.85 and 0.6 the beds were not seen from the whole picture's
camera). *Trees*: `GROWN_THICK` 42 cm, December's own 44 less the foot's widening, 70 to 77 cm through; sizes 0.84 to 0.92, the
smallest at which no bough of the make `tree_7` is lower than 1.9 m (227 cm at size 1); the fork at 0.66 of the thin tree's and
boughs from the trunk's upper third, which is as low as that rule allows; twigs in threes, half as wide again; `BELT_APART` 5.5 m,
which makes two to three trees deep in the 12 m between the rim and the brink; 110 to 200 a floor (`GROWN`: ten floors had 157 to
185); one or two in the churchyard, four along the road and four on the green at the most, one behind a house in five. *Walls*: a
third of the yards are walled (`YARD_WALLED` 0.35: a piece of wall is 1,128 triangles, a piece of fence 60 to 84); no piece of wall
farther than 6.6 m from the next (`WALL_NEXT`, a piece and a half), and one that would be is a piece of fence. *Lanes*: the band's
half width 1.5 m, wandering by 0.3 and broken by 0.22 at its edge, which passes over 0.3 m (`village_land.CHURNED`): 2.5 to 3.5 m;
its colour (0.0075, 0.0060, 0.0045) over 72 of 100 of the ground, roughness 0.80: at 0.5 the band mirrored the sky and stood PALER
than the ground; the ruts at 0.75; puddles where noise of 1.4 m is above 0.45, in the parts noise of 11 m names. *Ground*: the frost
0.90 thick where its own picture is thick and half of that where it is thin (`THICKEST`, `THROUGH`), so that grass shows through;
the bare earth 0.74 to 1.16 of its colour over 21 m (`REGION`); a tuft at 42 of 100 places of the 0.6 m grid, more and fewer by 60
over 6 m (`TUFTS`): 30,000 to 34,000 a floor, about 1,050 triangles in a view. *Stone*: 0.60 of its picture and frost on 0.20 of
what looks up (0.15 on a gravestone), where it was 0.45 and 0.30. Measured in the whole picture: the lit tops of the churchyard's
wall and stones stand at 103 to 127 of 255 beside frosted ground of 90 to 104 and bare earth of about 81. **The order's 85 to 105
beside 60 to 70 is the same step of about a half above the floor; this picture's floor is lighter than 60 to 70.**

**Chosen with step B7, each a judgement and not derived**, where the order gave a range or no number. Where these differ from the numbers of steps B5 and B6 in the paragraphs before and after this one, step B7's hold. Fields of **8 to 16 graves,
four or five** of them: with the old rows that gives the order's 45 to 70. The fresh field **8 to 12 m** from the wall and not at
it: an island keeps 8 m from the next, so that one walks round it. The court **20 m deep and as wide as the chapel's own ground**,
16 to 32 m: the order's places are 18 to 30 m, and a cell is 4 m. Places for a fight **20 to 28 m**: five to seven cells. Groups
**48 m apart**, a house **26 m** from its group's middle at the most: a group of six with its yard is about 50 m across. **Seven
of ten** houses side by side with another of their group: without it one house in twenty stood within 8 m of the next of its
group, wall to wall; with it 29 of 100 stand 3 to 8 m from it and 4 of 100 nearer, measured on five floors (a cell is 4 m and a
house's island is its cells, so the others stand 8 to 12 m from the next). Rows of the rim **26 to 40 m** apart: two to three houses left out. **57 to 66
scenes** are aimed at: the lower half of the order's 55 to 75, because the order asks for open ground between the groups. **Two wells
and five carts at the road**: fewer scenes, the same share. **Sixteen lone trees** on the walked ground, eight of them on the
green: without those of the green 66 to 85 of 100 views held something built or grown on five floors. Grown trees **0.71 to 0.93** of a piece
13 to 15 m high with a trunk of 39 cm: the order's 9 to 14 m and 40 to 70 cm (50 to 67). **Nine metres** between two grown trees:
two crowns touch at the most. Frost on **37 of 100**: the middle of the order's third to two fifths. Its sizes **30 and 13 m**: the
order's 10 to 30 m. The lee **7 m**: what a ridge 5.5 m high throws as shadow at this moon. Bare **2 m** round an open grave: its
heap of earth. The brink **18 m** out: behind the last tree of the ring at 17 m. The whole village is drawn from **99.4 m**, the
distance of December's camera from what it looks at, and looks at the middle of the way from the gate to the chapel's door.

**Chosen with step B6, each a judgement and not derived.** The moon at **38 degrees**: the middle of the order's 36 to 40. The moon
0.92 and the sky 1.7 times as strong: the least sky with which the floor in every measured shadow is shown at 44 of 100 and more of
the lit floor; with more the moonlight goes flat. **Five places of bones**, each once: the order's "about half as many" of the
eight stacks of step B5, and one for each form it names (a straight wall, a heap, a fallen stack, one under a cloth, one with a row
of skulls); four would be the exact half and would leave one form out. A long table in the open **twice** a floor: it is the scene
one knows again first. **Small is 5.4 by 3.8 m**:
a third of a place of 16 m; **two** at a rim: the order's "small scenes may stand at the rim" and two ways round everything. In the
open, graves are tried first 25 times of a hundred, the trestles 25, waiting coffins 22, a table or what a house held 16, bones 12.
**Three wells and seven carts**: the variants of the well and of the road were not used up with two and five. The patches' sizes
1.7, 3.3 and 6 m: the order's 2 to 6 m. Frost gathers 0.9 m behind a thing, with 0.40 of its number; worn ground takes 0.55,
eaves 0.50, fresh earth 0.60, soot 0.80: tried in a prototype outside Blender until about half of the ground was frosted (41 to 50
of 100 over the quarter, 34 to 58 in single views). Eaves 1 m: a roof's overhang and the lee of the wall. A hollow from 25 cm: half of what the land outside rolls by. A furrow piece
every 2.2 m: 20 cm of overlap, so no gap shows at a bend. The olive brown 38 of 100 in bare earth and 30 in trodden: until the
darker quarter of a view matched December's colour. The whole village is drawn from December's own direction (27 degrees down, 60
wide), from 1.26 times as far as shows the walked ground from side to side, so the houses at the rim are whole, and 0.15 stops darker
than the game's views: its middle is then still lighter than the middle of December's whole picture. A sheet of spilt ice is rough
0.45 where the pond's is 0.14: smoother, it mirrored the moon into the game's camera as a white blot (tried at 0.14 and 0.30).

## Not yet proved, and worse than December's pictures

**After the six corrections of 2026-12-30** (the paragraphs below this one describe step B7 before them). Drawn again: only the
whole picture of `hamlets` 41 and its picture from above; the five floors from above, the fifteen views and the eight views beside
December's show the floor BEFORE the corrections. Against December's whole picture: the churchyard is now known at once, but its
sunken beds are fainter than December's open pits; the belt of trees closes the edge, but a crown is twigs of flat strips where
December's are round to the tip; the lanes are dark churned bands with ruts and a few frozen puddles, darker and bluer than
December's road; the frost's rim breaks into isles, and from above the isles still show the cells of the picture `which` that
moves it; the bare earth has more tufts and is a little darker and lighter over 21 m, and is still plainer than December's. **Not
done**: a yard's wall has no stones lying below its fallen place other than the piece `wall_2` itself; a scene of bones still
stands at one piece of wall of its own; the walls and fences of a yard stand on three sides of it, 4 m behind the house, which is
a small yard. **A floor has two to five places of bones** now, where it had four or five: the yards take their room.

Nothing was run in the game: frame time, mist cost, the floor's brightness and how enemies move here are stage 2's to measure, and so
is the fading of a tree's bark near the camera, which the game is to do as the drawings do. The tier changes nothing in a floor today.

**What step B7 does not keep of its order.** (1) **3 to 8 m between two houses of a group** is reached by about a third of them,
wall to wall; the others stand 8 to 12 m from the next, because a house's island is whole cells of 4 m with the 4 m behind it. (2)
**Low walls, fences and hedges that make yards and gardens between the houses** are few: a house has its lot behind it and its
table before it, and the churchyard has its old rows, but no fence closes a garden between two houses, because every island is
walked round. (3) **The fresh field lies 8 to 12 m from the wall**, not at it. (4) **The court is 16 m wide on some floors**, where
the order's open places are 18 to 30 m. (5) **The churchyard is not walked round**: one cannot fight in its fields, and an enemy
that stands among the graves is reached only by a shot or a leap, as over every open grave. (6) Of the scenes a floor has, 15 to
28 are of the kind "cart" (coffins waiting, carried out, dropped): it is the kind with the most variants. (7) Floors have two
groups more often than three or four (the middle of twenty floors: two). (8) December's stones under 3 cm are models here, 12
triangles each; for the game they belong in the earth's picture.

**Steps and a burnt house have two variants each**, not four: a floor has one of each. The
five whole floors (end 11, mound 21, side 31, hamlets 41, wood 51) were drawn once each, from above and at three places by chance
(`C:/f2_shots/sheets/village_b7_five_floors_from_above.jpg`, `village_b7_views.jpg`); their plans as plain blocks are on
`village_b7_five_plans.jpg`. Of the other floors that were measured, nothing was drawn.

**"At least 40 of 100 of the lit floor's brightness" holds as the picture shows it** (44 to 70 of 100 in the eight views of the
quarter in step B6) **and not as light** (20 to 52 of 100): with the sky stronger than 1.7 times the moonlight goes flat.
December's own pictures have 23 and 46 of 100 as shown at the two places measured (9 and 24 as light). Not measured again in
step B7: the light was not changed.

**Worse than December's own views**, laid side by side on the sheet (`C:/f2_shots/sheets/village_b7_beside_december.jpg`: the
quarter of `mound`, seed 21, choice 6). Of the eight views one is stronger here (7: a cart with four coffins and a fallen wall,
where December has three graves and a roof), three are about even (2: the churchyard's wall, hedges and a tree's shadow against a
fence and a tree; 1 and 5: a house, the road's ruts with ice and a bench or trestles against two open graves and a cart) and four
are weaker (3, 6 and 8: the furrow, the road, footprints and a field of frost, with nothing standing; 4: the wall and a house's
corner, where December has the coffin makers' yard). In step B6 three were stronger, three even and two weaker. **From the game's
camera this quarter is weaker than in step B6**: chance set six of the eight on the court before the chapel and on the road, which
the order leaves open and bare, and a floor has half as many scenes. The bare earth is December's picture, but it lies in large
areas now, so a view of it holds less than December's dapple of frost and earth. December's house wood and the chapel's stone are
richer than the light models of this floor.

**The whole village under the moon** (`whole=3840 near=1`: `hamlets`, seed 41, from December's own direction and from December's
99.4 m; `C:/f2_shots/sheets/village_b7_whole.png`, and beside December's on `village_b7_whole_beside_december.jpg`), judged against
December's whole picture in four things. **Composition: about even.** There is a middle and a way that leads the eye: the road
runs up to the churchyard's gate and the chapel, the churchyard lies behind its wall with its fields of open graves, the houses
stand in two groups to the left and right of the road, large in front and small behind. December's ring of houses is closer, and
the right foreground here is one large field of frost, a place for a fight. **Trees: weaker.** The ring stands and is seen, since
the land breaks off behind it, but its trees are 9 to 14 m high and 45 to 60 on a floor half again as wide, where December's are up
to about 18 m with trunks up to a metre thick and stand shoulder to shoulder. **Ground: weaker.** The frost lies in large areas
that follow the land, as ordered, and the earth has December's stones and tufts, but from 99 m the bare earth is one even tone,
where December's whole ground is a dapple. **Light: even**; the picture is a little lighter (its mean 69, 73, 75 of 255 against
61, 65, 68). The first whole picture of this step was of `end`, seed 11: its ring of trees was sunk in the brink and half of it
was an empty field. The brink, the trunks' thickness, the rim of the frost and the choice of the floor were corrected after it,
once, as the order asks when a picture is weaker in more than one of the four.

`faults` passed on 200 seeds (above). Three guard proofs ran in step B7, each failing with the break in and passing with it out:
the road runs through the churchyard's gate; three grown trees in one view of an open place are named; the road and the ground
round an open grave are bare of frost. (Step B6's three: a scene a fourth time or 20 m from itself; a scene in the middle of a
place for a fight; frost behind what stands and not all round it.)
