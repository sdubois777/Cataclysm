# The Void's floating town: how a floor is made

**2027-01-01. The ground, its torn side, the depth, the light, what is sown, and the houses, the chapel, the black arms, the growth, the fountain and the things of
a town stand on every floor of it.** Two in three of the Void's ordinary dungeons are played through it, every floor a town of its own; `Cataclysm.VoidTown [tier] [seed] yes` opens one at once.
The decisions are in `docs/DECISIONS.md` (2026-12-23 and later). The measure of every look is the three pictures the owner approved, a street, the square
and the chapel. They and the tools' working pictures are not in git.

## From a seed to a floor

| Step | Where | What it does |
|---|---|---|
| Plan | `FCataclysmTownMaker`, `FCataclysmTownPlan` | Cells of 4 m: street, ground, house or depth; the blocks (square, chapel, gate, garden, yard, bridge, field); the fountain, the chapel's room and door. |
| Standing | `FCataclysmTownStanding::Of` | Which piece of `CataclysmTownPieces` stands where, what each stops, which open cells groups take, and where growth darkens the ground. |
| Layout | `FCataclysmTownLayout::Of` | Which laying of stones each cell has: rows across a street with kerbs, rings round the fountain with up to three pale ones, slabs in the chapel; how large, how pale, how much is gone. |
| Soil | `FCataclysmTownSoil::Of` | Fields with a point every 16.7 cm: how far past the line where a body is stopped, the torn line, where paving is gone, how deep the ground has sunk, cracks, where feet have worn it, where dirt and moss lie, where earth is washed over. Plates that hang beside the town. |
| Shapes | `MakeGround`, `MakeTorn` | The ground as triangles cut at the torn line, and the torn side under it. On several threads. |
| Sown | `FCataclysmTownSown::Of` | Where grass, stones, loose paving stones, slates, clods, drifting stones and dust are. Also on several threads. |
| Raise | `ACataclysmTownGround::RaiseMore` | Models, the floor's own pictures for the material (`Dress`), the depth's plane, the light. |

The same seed always gives the same floor, and none of it is saved: a loaded floor is made again from its plan.

## The limits of the ground

Held by `Cataclysm.TownSoil.` (200 floors) and, for the drawing, by `tools/tests/test_void_town.py`.

- Wherever a body can stand and up to 10 cm past it there is ground, except in a crack; a crack is at most 30 cm wide.
- No ground is drawn more than 150 cm past the line where a body is stopped, no paving more than 60 cm past it, and what lies beyond 60 cm has sunk by
  13 cm or more and is bare. A larger hole is only where the plan has depth.
- Nothing sown on walked ground is higher than 22 cm, and none of it has collision or is told to the navigation.
- What drifts stays 15 cm or more away from where a body can be and under 20 cm, its drift included. The dust lies below the ground.
- No clod of the torn side comes up over walked ground.
- A tuft is lower where the ground falls away under it: on the tilted slabs in the depth 79 points on 20 floors stood higher than 22 cm over it.

## What stands where

Held by `Cataclysm.TownStanding.` over 200 floors. The camera looks along +X and down by 60 degrees.

- **No house, wall or standing column of a closed cell stands straight before walked ground**: 5.5 m hide 3.2 m behind them, so a closed strip of 4 m is enough; where there is
  none, low walls and heaps stand. Exception: a standing column of the chapel, a shaft of 60 cm; where none has a closed cell behind it, up to two stand all the same.
- **Every plot is filled**, a house as large as its plot allows and 1.15 times its size at most; a ruin on about every third. The same house never stands twice
  within 25 m unless nothing else fits (one in 200 houses).
- **The chapel's walls stand at the side of their cell that faces the room.** They are torn down where a low wall or corner follows. Outside them lie stones and
  growth up to the line where a body is stopped: that strip stays closed, because walked ground is cut by cells.
- **No body is stopped more than 60 cm before something it sees**, beside every closed cell along walked ground. An arm counts with its own outline, 20 lengths (`Parts`), not with
  its box. `Mend` lays stones where nothing would be seen.
- **The black arms**: 4 to 7 on a floor (three where the edge has no more room), 26 m apart, closer on a floor with few edges. They stand in the depth, lie over an edge or go round a
  house of 2 by 2 cells at the depth, which is cut out of a larger plot where it has to be; no length of one comes between the camera and the chest or head of somebody on
  walked ground. Up to three stand left of a way, for the sun goes to the right and their shadow falls on it.
- **Things**: the fountain with its eye (1.55 times its size, for four cells are closed for it); one well, up to three stalls and three carts on closed cells;
  barrels, crates, sacks, jars and benches at the walls of houses, one to three together in up to 16 places, all of them in the outer 1.3 m of a cell so
  that its middle stays free. In ruins lie hearths, beds, rafters and slates.
- **Groups on open ground**: a nest of growth with eyes (three or more a floor), a market corner, a broken cart, a well, two columns, two tombs, each of at most 2 by 2 cells
  (`Groups`), none higher than 2.3 m, 8 m apart, none within 3 cells of start, stairs and chapel door nor in the boss's room, on at most 6 of 100 walked cells. Of the screens on
  the shortest way to the stairs (`FCataclysmTownScreens`) at least 80 of 100 show two kinds, one of them large. About 2 of 100 show none: there these limits leave no room.
- **Three to five houses have sunk into the depth**, 7 to 13 m down and tilted.
- **The burning city lies under the last floor only**, the one with the boss: its picture is 65 m down and is seen through a pit of three cells by three near the
  chapel. Up to five arms reach over that pit's border. `M_Void_Depth` is open there (`HoleX`, `HoleY`, `HoleDeep`, `HoleWide`), worked out where the
  eye's line passes the floor, so the hole stays where the ground is while one walks. The `drift` pieces are not used: the ground hangs its own.
- **Outside the groups every walked cell's middle stays free**, and round a group the widest creature (1.75 m) still finds every way. The generator writes down the groups'
  cells (`TakenCells`), those where that creature has no room (`BarredCells`, 7 of 100) and the columns' feet. Neither the floor's creatures nor those a modifier brings in later
  (`ConvergenceArrivalCells`, `FarthestWalkableCellFrom`, `NecroticBloomWaveCells`) are put down in a barred cell, and no chasm, pillar or pit comes up in one
  (`CellsTheFloorHolds`). A wagon or procession plans its way round groups and columns (`CloseForWhatRolls`).
- What is a metre high or more stops a body and a shot, what is lower only a body, with a block of 120 cm: a body would step onto 45. Of the growth only the sacs and the nests stop
  one; slime, ground growth and the arms do not. The navigation knows all of it.
- Growth, sacs, slime, drums, small things and what lies in ruins throw no shadow. One instanced part for each kind of piece, kept from floor to floor.

## The materials

`tools/generate_void_town.py` makes them in the editor, from pictures that `tools/models/void_ground.py pictures <folder>` draws. All of it is our own.

| Material | For | What it does |
|---|---|---|
| `M_Void_Ground` | the ground | Lays the paving's picture stone by stone: each has its own tone, tilt and depth and is there or gone as a whole. Under it earth in two lays. It reads three pictures the floor makes of itself (`Fields`, `Whose`, `Layings`). |
| `M_Void_Torn` | the torn side and its clods | Earth in the first metre, darker below. Violet only on what looks down. No strokes in its colour: lines looked drawn. |
| `M_Void_Depth` | one plane 19 m below | Glows by itself. Nearly black violet, with veins that branch and fade; its haze is read from the same picture where the eye's line passes higher, so it slides as the camera moves. |
| `M_Void_Small`, `M_Void_Drifting` | stones and slates | One tint for each kind, a tone for each piece. The drifting ones move in the material, so their parts stay static. |
| `M_Void_Grass` | tufts | Blades as shapes, no picture. They lie to one side and cross: blades going out from one point looked like a flower. |
| `M_Void_Dust` | thin dust at the edge | Blended, a fifth of it at most. |

**The engine doubles what glows.** Its fixed exposure is one step brighter than one (`r.DefaultFeature.AutoExposure.Bias` is 1 when nobody sets it), so a
glowing colour is worked out through the film curve and then halved. The first depth in the game was twice too bright for that reason. Lit ground was not:
its light was found in the game's own pictures.

The depth on the approved picture, of 255: middle 9, 7, 29; darkest tenth 4, 4, 18; brightest fiftieth 38, 29, 91 to 48, 39, 107.

## What is sown, and how many on a floor

Mean of 40 floors, counted outside the engine: 23,714 tufts, 13,398 small stones, 3,221 loose paving stones, 2,720 slates, 5,019 clods, 8,188 drifting stones,
254 sheets of dust. Instances of 33 shapes, none throws a shadow, and all but the clods end 70 m from the camera.

- **Grass** grows where paving is gone, in dirt along kerbs and walls, and at every edge, in clouds of its own; thinner between walls and in ruins, and nowhere
  that the Void's growth has darkened the ground.
- **Slates** lie in heaps below two or three sides of a house; they follow `SolidsOf`, so a house that moves takes them with it.
- **Clods** are what makes the torn side's ledges: broad flat ones in the first half metre, lumps below. They wear the torn side's own look.
- **Drifting stones** are densest within a few metres of the ground, 5 to 60 cm, and hang down to about 3.5 m below it.

## The light

`FCataclysmTownLight` holds the sun's and the sky's strength and colour. They were worked out on 2027-01-01 from one game with the sun alone and one with the
sky alone. The sun has to give most of the light, or nothing throws a shadow. The level's sky is lit by this same sun: what the sky gives grows with both
numbers. Walls take the sky away from the ground at their feet; `IntoTheShade` gives a share of it back (the engine's own `LumenSkylightLeaking`), so that
whoever stands there is seen. Chosen from three on 2027-01-01: sun 2.0, sky 5.8, all of that share, for the hard shadow. The chapel's slabs are paler stone and lie open to the sun,
so their tone is 0.68. The level's own sun, sky and fog are remembered once for the level and put back when its last town goes.

## To look at it, and what it costs

`python tools/void_town_floor.py <worktree> <folder> --approved <street> <square> <chapel>` starts the game twice: the light at one place, the places of two
floors and four of a last floor, a walk over a floor and one along an edge; then the cost among twelve creatures, with parts taken away in turn. `--short` takes few views, one walk and one cost. It lays the approved pictures beside
ours and measures both the same way.

Measured on 2027-01-01 before the groups: the whole floor of seed 1 with twelve creatures 7.351 ms on the graphics card and 1.471 ms on the game's thread; of it the houses 0.6,
the small shadows 0.22, grass and stones 0.16. The limits are 7.6 and 5.7 ms. Raising a floor took 130 to 235 ms; the first one of a
game 1,165 ms, 955 of them for reading the materials and their pictures. `ACataclysmTownGround::Files()` names them for who wants them read ahead.

`python tools/village_film.py <worktree> <folder> <seed> --dungeon town` films a dungeon played through the town: four floors from above, the last floor's
boss, a run along the streets with two fights to the stairs and onto the next floor, and the cost of a frame there.

## What is not done

- The files are read ahead in the capital and when a walk begins (`ACataclysmOpenGround::ReadAheadFor`), and not for a walk continued inside a town.
