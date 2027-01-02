# War's battlefield: how a floor is made

**2027-01-01. The ground, its trenches, its water, what is sown, and the bridges, engines, tents, palisades, stakes, the great sword, the brow with the burning city and the
groups on the open ground stand on every floor of it.** Two in three of War's ordinary dungeons are played over it, every floor a field of its own;
`Cataclysm.WarField [tier] [seed] yes` opens one at once. The decisions are in `docs/DECISIONS.md` (2026-12-23, "War's battlefield as a floor, in grey", and later). The measure
of every look is the picture the owner approved, a trench with the great sword. It and the tools' working pictures are not in git.

## From a seed to a floor

| Step | Where | What it does |
|---|---|---|
| Plan | `FCataclysmFieldMaker`, `FCataclysmFieldPlan` | 42 by 28 cells of 4 m: mud, trench, way over, pit, stakes, tent, palisade, plain. 4 or 5 trenches with three ways over each, 2 cells wide. |
| Standing | `FCataclysmFieldStanding::Of` | The groups on open ground; which piece of `CataclysmFieldPieces` stands where, and the blocks that stop a body. Worked out ONCE for a floor. |
| Traces | `FCataclysmFieldTraces::Of` | Where wheels rolled, feet stood, balls struck and fires burnt: ruts, prints, craters, puddles, rings and banks. |
| Soil | `FCataclysmFieldSoil::Of` | Fields with a point every 16.7 cm: height, water, how trodden, smooth, dry, fresh or burnt the mud is. Asked afterwards with `HeightAt`. |
| Shapes | `MakeGround` | The ground as triangles: fine where something is dug, squares of a metre elsewhere. On several threads. |
| Sown | `FCataclysmFieldSown::Of` | Where clods, stones, dry grass, straw, splinters and arrows lie. |
| Raise | `ACataclysmFieldGround::RaiseMore` | Pieces, blocks, fires, models, the floor's own pictures for the material (`Dress`). |

The same seed always gives the same floor, and none of it is saved. **The generator writes the standing into the plan** (`FieldStands`, `TakenCells`, `BarredCells`), and everybody
asks `FCataclysmFieldStanding::For(Plan)`. Worked out again on a plan some of whose cells were filled in between, it would be another one.

## The ground

Held by `Cataclysm.FieldSoil.` and `Cataclysm.FieldFloor.` on a strip and on three whole floors.

- Walked ground is level: it rises 0.8 cm at most over the flat floor a body stands on. Ruts, puddles and craters are hollows below it with water in them; a crater's rim rises 21 cm at most.
- A trench is 2.35 m deep with water from 2.09 m down; its near wall is hidden, its far wall is what one sees. Its bank lies behind it and stays low.
- No gap between two parts of the ground is wider than a centimetre, and no part lies twice. The widest found was 0.2 cm.
- **Three kinds of mud, each where it has a reason**: trodden (about 40 of 100) along carts' ways, at crossings, along trenches and round gun pits, camps and squads; dry crust
  (20) on rises; smooth (40) on the open ground between; dark and wet in hollows, in craters and beside water. Patches are 3 to 25 m wide and fade into one another over 1 to 2 m, where
  the higher relief of the two wins. The rises are in the eye alone: a body's feet are on a level floor.
- **Water is never lighter than 95 of 255**, however far away, 45 in a trench, and has an edge of dark wet mud. Two ruts cross in view at most once; water stands in about half their length.
- **A pit has a closed bank all round**, and its road ends at the bank's foot. **Stakes stand on a bank** of dug earth, 50 cm high, as deep as their cells.
- A whole floor has 305,000 to 357,000 triangles. Flat parts throw no shadow; 262,000 to 315,000 do.

## What stands where

Held by `Cataclysm.FieldFloor.` and `Cataclysm.WarField.` over 100 to 200 floors. The camera looks along +X and down by 60 degrees: a thing of height H hides 0.58 H behind it.

- **Trenches** wear wattle and boards, struts and a floor of boards, follow every cell, and close at the ends with a cheek. Ways over are a bridge, boards on earth or filled ground.
- **Engines** stand in the plan's pits with their front to the camera: bombard, trebuchet, catapult or ram, whole or broken. A trebuchet, 8 m high, is never
  nearer than 6 m to the shortest way. The broken ram's torn side looks to camera and sun.
- **The great sword** lies in its crater over a filled way: its blade crosses the trench and is walked on; guard and hilt close one cell before the brim.
- **The palisade** goes round the arrival's corners; the gate beside it is shut with stakes. **Tents** stand on plots of two by two cells. Neither stands straight before walked ground.
- **The brow**: behind the last strip the ground falls away, and at ONE place of it, before the stairs, lies the plain with the burning city (`far_end`). The war table stands
  beside the stairs on a boss's floor only. Its edge is a broken bank: it wanders within 1.5 m past the walked ground, up to 26 cm lower than that. Behind it the ground falls at
  74 degrees, steeper than the camera looks down there (63), so that one sees the plain right behind the edge and nothing of the slope's end. The slope is uneven by about 30 cm
  each way, however deep.
- **Groups on open ground**: on a floor about 5 that stand (camp, stores, stone balls, standard, wreck) and 8 that lie flat (full crater, fallen engine, cart or standard, shields).
  At least 8 m lie between two of them and 3 cells between them and a way over, the start and the stairs. None lies on the shortest way.
- **No screen is empty.** A screen is what the camera shows: 9.2 m ahead of the player, 3.9 m behind, and a little less to each side than it shows. Of 11,545 screens on the way
  over 200 floors none was empty, 88 of 100 showed two kinds of thing and 64 something higher than a metre. The limits are 0, 80 and 60.
- **Small things lie in heaps** at what they belong to: straw at tents and stores, splinters at engines, arrows where squads stood. About 17,000 clods lie where something was dug,
  and 1,800 stones and 1,900 tufts in patches. None is higher than 22 cm over walked ground, and none lies under a group.

## What stops whom

- **A piece has its own blocks**, from its row, turned with it: 211 a floor, never lower than 120 cm, because a body would step onto less. A shot passes over what is lower than a
  metre. A pit is one low block of 12 by 12 m, the bank's height, and its engine has its own.
- **No body is stopped more than 60 cm before something it sees**, at the large groups too. What lies flat stops nobody.
- **1.3 of 100 walked cells are stood on** (the limit is 5). Round all of it a body of 1.75 m radius still finds every way: that is walked in the test, not reckoned.
- `TakenCells` are those cells; `BarredCells` are they and all in whose middle the widest creature has no room. No creature and no rule's object comes into a barred cell. The
  supply wagon and the procession go round the taken ones (`CloseForWhatRolls`).
- Squads stand on the ground the plan keeps for them, and in an ordinary dungeon a group may stand there too. War's siege keeps it free: `Of(Plan, bKeepsSquads = true)`.
- **No place of a squad lies under a group** (`FCataclysmWarFormationRules`): the line goes round what stands, and a place under it moves to the ground beside it.

## The materials and the fires

`tools/generate_war_field.py` makes them in the editor, from pictures that `tools/models/war_mud.py` draws. The pieces come from `tools/generate_war_pieces.py`. All of it is our own.

| Material | For | What it does |
|---|---|---|
| `M_War_Ground` | the ground | Blends the three muds by the floor's own pictures; prints, ruts, water that mirrors a grey sky; below the brow it fades into haze (`Down`). |
| `M_War_Sown` | what is sown | One tint for each kind; grass stands on its foot. |
| `M_War_Piece` | everything built | Wood, iron and camp: a picture each, and in a corner's colour its tone, how much mud is on it, how burnt it is and where it glows. |
| `M_War_Far` | the plain and the city | A picture under haze; what is warm in it flickers. |
| `M_War_Flame`, `M_War_FireSmoke` | the fires | Cards that turn to the eye. |

**Four lamps** burn at the fires nearest to the player and go with him (`FCataclysmFieldFires`); none throws a shadow. Every other fire only glows.
Ground in the sun is to be 78 to 90 of 255, red to blue about 1.2, a body's shadow about 46.

## To look at it, and what it costs

`python tools/war_field_floor.py <worktree> <folder> --approved <picture>` starts the game twice: the places of two floors and a walk of half a minute with two fights, then what a
frame costs among twelve creatures with parts taken away in turn. The floor is judged by 24 moments of the walk (`moments.png`), not by single pictures.
`python tools/village_film.py <worktree> <folder> <seed> --dungeon field` films a dungeon played over it.

The limits: among twelve creatures 7.6 ms on the graphics card and 5.7 on the game's thread; raising a floor 450 ms, and 900 in a test on a busy machine.

## What is not done

- **The finished floor has not been measured in the engine**: the counts above are from the same code built outside it, on 2027-01-01. What the engine measures is recorded with its run.
- The looks of the last floor of War's siege, its commander's, in the engine. The floor itself is a plan of its own, `FCataclysmCommandersField`: 13 by 9 cells of open mud with no trench, two rows of nine flags 6 m apart
  that stop nobody, two of War's standards where he commands from, a hill with a third and one weapon at three times its size behind the far edge, outside the walked ground. `Cataclysm.SiegeCommander [tier] yes` opens the siege on it.
- What floors 1 to 7 of the siege change of the field: `FCataclysmFieldPlan::Siege`. The army's squads keep their ground; the weapons' pits are ground, each bank with a gap of 3 m on the side the player comes from, and no rule puts anything before a gap. Each weapon stands in the middle of its pit, the trebuchet at 0.85 of its size, so that one walks round it on all four sides.
- The files are read ahead in the capital and when a walk begins (`ACataclysmOpenGround::ReadAheadFor`), and not for a walk continued on a field.
