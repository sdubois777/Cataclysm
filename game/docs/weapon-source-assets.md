# Source art for the equipped weapon

## Our own models, since 2026-12-31

**Every weapon base gets a model of its own, made from nothing by our own scripts**, on the owner's word: "2d/3d models for
the rest of the gear". Until then all five bases of a type were drawn with the type's one mesh.

| Type | Its bases | Drawn with |
|---|---|---|
| Sword | Sword, Broadsword, Falchion, Flayer, Rune Sword | our own |
| Greatsword | Greatsword, Claymore, Flamberge, Executioner's Sword, Zweihander | our own |
| Dagger | Dagger, Stiletto, Kris, Dirk, Athame | our own |
| Axe, Greataxe, Warhammer, Spear, Staff, Shield, both crossbows | five each | the bought pack's one mesh for the type, until their batch |
| Wand, Whip | five each | our own one model for the type, until their batch |
| Fist | five | nothing, until its batch |

- **Where they lie:** `/Game/Models/Weapons/<Type>/SM_Weapon_<Base>`, with `MI_Weapon_<Base>` and three textures. All share
  the material `/Game/Models/Weapons/M_Weapon_Made`.
- **How each is held:** the middle of the right hand's grip is the origin, +Z runs to the tip, the edge lies along X, and the
  size is true. So the table's Scale is 1 and its six grip figures are 0 for every one of them.
- **How they are made:** `tools/models/weapon_recipes.py` says what each weapon is, `weapon_kit.py` makes the parts and bakes
  the fine shape into the light one, `weapon_models.py` is the command. `tools/import_weapons.py` brings them in.
- **Their pictures** for the inventory come out of the same command; `tools/item_pictures.py collect` takes them into
  `game/SourceArt/ItemPictures/` and `tools/import_item_pictures.py` makes the assets.
- **A skill that throws, plants or lodges the weapon draws the one that is worn** (`UCataclysmWeaponMeshes::WornAs`). Its
  tags name the type alone, so a Kris left in an enemy would otherwise be a plain dagger. Of two different weapons of one type it is
  the one in the hand that throws. **Four things are no weapon of the player's and keep what they drew:** War's Skirmish flies
  `SM_War_ThrownSword` (`CataclysmWarLooks.cpp`), and a wood of raised weapons (`ACataclysmSkillModel::RaiseAWood`), the spear of
  Death's devices (`CataclysmSkillVisualsDeathSpear.cpp`) and the banner on a grave (`CataclysmDeathGraves.cpp`) draw the type's first.

What follows is about the bought pack, and is still true of the types that draw it.

Which mesh is drawn in the character's hand for each of the fourteen weapon
bases, and the measurements behind each choice.

Written 2026-09-01 for issue #1125, which drew a weapon in the player's hand for
the first time. Before it, a player could equip a Greataxe, see its stats and its
six skills change, and see nothing at all change on screen.

**Everything measured here was read through the editor** on 2026-09-01 from the
assets in `game/Content/Medieval_Weapons/` and
`game/Content/Characters/Mannequins/`. It is not an estimate.

## The pack

**Dark Fantasy Weapons** by Hivemind, from the project owner's Fab library,
installed 2026-09-01. It lands as `game/Content/Medieval_Weapons/`, not under the
product name.

**2.7 GB, and `.gitignore` excludes it**, along with the two
`__ExternalActors__` subfolders its demo levels use — about 900 further files.
That is the same treatment the Paragon packs get and for the same reason: it is
third-party content that anyone who owns it can re-acquire, and committing it
would put gigabytes through Git LFS. This file is the durable record instead.

**It ships meshes and poses, no animations.** Its own listing says it "comes
ready with poses ... so you can quickly connect your favorite animation packs".

### Every weapon mesh in it

From `game/Content/Medieval_Weapons/Meshes/VOL2/`. Sizes are X by Y by Z in
centimetres, from each mesh's `ApproxSize` asset registry tag.

| Mesh | Size | Triangles |
|---|---|--:|
| `SM_Sword_1` | 18 x 4 x 88 | 17,907 |
| `SM_Sword_2` | 22 x 4 x 84 | 6,374 |
| `SM_Sword_3` | 23 x 3 x 93 | 8,114 |
| `SM_Dagger` | 6 x 2 x 34 | 4,300 |
| `SM_Axe` | 37 x 7 x 91 | 25,780 |
| `SM_Mace` | 18 x 17 x 83 | 11,807 |
| `SM_Scythe` | 37 x 8 x 82 | 13,402 |
| `SM_Spear` | 18 x 4 x 244 | 6,550 |
| `SM_Staff` | 17 x 9 x 106 | 10,194 |
| `SM_Shield_1` | 60 x 13 x 76 | 9,313 |
| `SM_Shield_2` | 67 x 14 x 69 | 6,584 |
| `SM_Shield_3` | 57 x 25 x 90 | 6,963 |
| `SM_Bow` | 32 x 10 x 122 | 10,776 |
| `SM_Crossbow` | 89 x 85 x 12 | 12,993 |
| `SM_ThrowingAxe` | 32 x 5 x 57 | 2,694 |

Rigged versions of the bow and crossbow also ship — `SKM_Bow`, `SKM_Crossbow`,
`SK_Bow`, with physics assets `PA_Bow` and `PA_Crossbow`. Nothing uses them; the
static meshes are what a hand holds.

**The product listing undercounted.** It named two swords and two shields. There
are three of each.

## The measurement that decided the mapping

**The character is 180.5 cm tall.** Read from `SKM_Manny_Simple`'s reference-pose
bounds: origin Z 90.25, box extent Z 90.27, so the mesh spans 0 to 180.5. Its
collision capsule is 96 cm half-height, so 192 cm.

**Against that, the pack has no two-handed melee weapon.** The three swords are
84 to 93 cm, the axe 91 and the mace 83 — all roughly half the character's
height, which is hip to shoulder, which is a one-handed weapon. Only the spear at
244 cm and the staff at 106 are two-handed as authored.

Six of the fourteen types are two-handed. Three of those six draw a
one-handed mesh scaled up; the Greatsword did so too until 2026-12-31.

## What each base draws

The table is the Weapon Meshes sheet of `docs/All_Things_Cataclysm.xlsx`, which
becomes `game/Data/WeaponMeshes.csv` and then `DT_WeaponMeshes`.

| Base | Hands | Mesh | Scale | Drawn length | Why |
|---|--:|---|--:|--:|---|
| Sword | 1 | `SM_Weapon_Sword` | 1.00 | 82 cm | our own, since 2026-12-31 |
| Dagger | 1 | `SM_Weapon_Dagger` | 1.00 | 34 cm | our own, since 2026-12-31 |
| Axe | 1 | `SM_Axe` | 1.00 | 91 cm | exact |
| Shield | 1 | `SM_Shield_1` | 1.00 | 76 cm | exact, three to choose from |
| Crossbow | 1 | `SM_Crossbow` | 0.60 | 53 cm wide | the owner asked for a smaller one (issue #1131) |
| Spear | 2 | `SM_Spear` | 1.00 | 244 cm | already two-handed |
| Staff | 2 | `SM_Staff` | 1.00 | 106 cm | already two-handed |
| Greatsword | 2 | `SM_Weapon_Greatsword` | 1.00 | 180 cm | our own, since 2026-12-31 |
| Greataxe | 2 | `SM_Axe` | 1.75 | 159 cm | the one-handed axe, scaled |
| Warhammer | 2 | `SM_Mace` | 1.75 | 145 cm | the mace, scaled |
| Two-Handed Crossbow | 2 | `SM_Crossbow` | 1.40 | 125 cm wide | the same crossbow, larger |
| Fist | 1 | none | — | — | **unarmed draws nothing, by design** |
| Wand | 1 | `SM_Weapon_Wand` | 1.00 | — | our own model, `/Game/Models/Weapons`; nothing suitable in the pack |
| Whip | 1 | `SM_Weapon_Whip` | 1.00 | — | our own model, `/Game/Models/Weapons`; nothing suitable in the pack |

**In the hand the Whip is drawn with a model that moves, since 2026-12-25.** `SK_Weapon_Whip` has a row of 29 bones, and
`game/Source/Cataclysm/Items/CataclysmWhipRope.cpp` moves its lash as a rope that drags on the floor. `tools/models/whip_model.py` makes the model and
its pictures from nothing and `tools/import_whip.py` brings them in. `SM_Weapon_Whip`, the coil, stays the hand's own mesh and is not drawn there;
skills that plant, bury or throw the weapon draw it. Without `SK_Weapon_Whip` the coil is drawn in the hand too.

### Why the scale figures are what they are

**The Greatsword, the Greataxe and the Warhammer are drawn at 1.75, ruled on issue
#1130 on 2026-09-14 under the owner's delegation. The Two-Handed Crossbow was too, and
is at 1.40 since 2026-12-24, chosen from pictures.** The owner played the game on 2026-09-01
and reported the two-handed weapons too small at 1.45 (and 1.25 for the
crossbow). The scales are in the data rather than in C++ so that changing one
costs no rebuild, and `tools/tests/test_a_weapon_is_drawn_in_the_hand.py` pins
each of the four, and the Spear and the Staff at 1.

At 1.75 the drawn lengths sit inside what real two-handed weapons measure: a
zweihänder is 150 to 180 cm, a Dane axe 120 to 170. The lengths in the table
are the pack's native lengths times the scale, not measured in the game.

1.45 was first chosen because **uniform scaling thickens the grip as well as
lengthening the blade**. **Whether the grip still fits the hand at 1.75 is a
prediction nobody has looked at**: no test can see it, because the automation
tests run without rendering, and somebody has to look in the game.

**The Greataxe uses the axe rather than the scythe.** Issue #1125 proposed the
scythe as an alternative and answered its own question: a scythe is not an axe. A
scaled axe is still recognisably an axe, and recognising the weapon matters more
than avoiding the scale.

### One base draws nothing, and that is recorded rather than left blank

The workbook writes the word `None` in the Mesh column rather than leaving the
cell empty, and `tools/generate_datatables.py` refuses a blank cell. That is so a
base nobody filled in can be told apart from a weapon that is meant to be
invisible — issue #1125 asked for exactly that: "Drawing nothing is a reasonable
answer; drawing nothing silently is not."

**The Fist is a design decision.** Unarmed should show no weapon. **The Wand and
the Whip drew nothing until 2026-12-23**, because the pack has nothing suitable
(issue #3180). They are our own models now, made by `tools/models/weapon_models.py`
and `weapon_import.py` of the models branch: the hand holds the origin and the
length points along +Z, so the scale is 1 and all six grip figures are 0. The
whip's material hangs its coils straight down however the hand is turned.
Both were looked at in the character's hand on 2026-12-23, in
pictures of `tools/weapon_grip_pictures.py`; nobody has played with them.

### Four pack meshes go unused

`SM_Sword_2`, `SM_Shield_2`, `SM_Shield_3`, `SM_Scythe`, `SM_Bow`,
`SM_ThrowingAxe` and the two arrows. **The design has no Bow base** — it has
Crossbow and Two-Handed Crossbow only. Whether a Bow should exist is a question
for the project owner rather than something to invent here; it is raised on
issue #1125.

## Where the hand holds each mesh

**The owner, play-testing on 2026-11-27: "he's holding the greatsword by the
tip.. instead of the handle".** The hand socket holds a mesh's origin, and nothing
moved it: until then each mesh was attached with no offset or turn. So where the
pack's author put the origin decided what the hand held.

**How it was measured, without the editor.** The owner's editor was open, so each
`.uasset` in `Medieval_Weapons/Meshes/VOL2` of the main checkout was read as bytes,
read-only:

- the stored bounds (`ExtendedBounds`) and the pack's own `WeaponSocket`, from the
  mesh's tagged properties;
- the vertex positions, from the mesh description's Oodle-compressed buffer,
  decompressed with the engine's own `oo2core.dll`;
- the mesh's width in 1 cm slices along its long axis Z. The crossguard is the
  widest slice, the grip the narrow run between it and the pommel, and the blade
  narrows to its tip.

The scripts were scratch work and are not committed. The bounds agree with the
sizes in the table above (SM_Sword_3: 22.5 x 3.1 x 92.7 cm against 23 x 3 x 93).

**The two swords and the dagger are measured here as they were drawn until 2026-12-31.** Nothing draws them now.

| Mesh | Origin is | Along Z | Verdict | Sure? |
|---|---|---|---|---|
| `SM_Sword_3` | the blade's tip | tip 0.9, crossguard 72-76, grip 78-88, pommel 89-93.5 | **held by the tip** | yes: the vertices and the pack's socket (Z 88.6) agree |
| `SM_Sword_1` | the blade's tip | tip -0.8, crossguard 55-62, grip 63-76, pommel 77-87 | **held by the tip** | yes |
| `SM_Dagger` | the blade's tip | tip -1.4, crossguard 19-22, grip 22-31, pommel 31-33 | **held by the tip** | yes |
| `SM_Mace` | on its plain shaft | wrapped grip -30 to -9, shaft -9 to 9, head 30-51 | held the right way, about 19 cm above its grip's middle | the grip's extent is a reading of the widths |
| `SM_Axe` | on its shaft, just above its butt | butt -19 to -4, shaft to 42, head 42-72 | right | yes |
| `SM_Staff` | on its shaft | foot -38, head 41-68 | right | yes |
| `SM_Spear` | at its butt | butt 0.8-41, shaft, head 163-244 | right way round, held at the very end; at Z 90 since 2026-12-23 | yes |
| `SM_Crossbow` | its middle | lies in X and Y, 12 cm deep in Z | across the hand; seen in the pictures of 2026-12-23: the bow is at -X, the butt at +X, the trigger at about X 18 | by looking |
| `SM_Shield_1` | its middle | 60 x 13 x 76 cm | lay flat in the hand; seen on 2026-12-23: the outer face is +Y | by looking |

**What changed.** The Weapon Meshes sheet gained six columns, written by
`tools/apply_weapon_grips_2026_11_27.py`: **Grip X, Grip Y, Grip Z**, the mesh
point the hand holds, in centimetres along the mesh's own axes before Scale; and
**Grip Pitch, Grip Yaw, Grip Roll**, the turn about it in degrees.
`UCataclysmWeaponMeshes::GripFor` turns a row into the hand component's relative
transform, which puts that point on the socket at the row's scale, and
`ACataclysmPlayerCharacter::DrawWeaponsInHands` sets it whenever a mesh is drawn.

| Base | Mesh | Grip Z | Grip Roll | Why |
|---|---|:-:|:-:|---|
| Sword, Dagger, Greatsword | our own | 0 | 0 | made with the grip's middle as the origin, since 2026-12-31; the pack's swords and dagger were held at 69.5, 26.5 and 83 and turned by 180 |
| Warhammer | `SM_Mace` | -19 | 0 | the wrapped grip's middle, a judgement |
| every other base | | 0 | 0 | held at its origin, as before, but for the four below |

**180 degrees of roll**, which no row has any more, is a turn about the mesh's X axis, the blade's width, so
the flat of the blade stays in the same plane and +Z, the direction a mesh held at
its origin points away from the hand, becomes the blade's direction.

**The crossbows, the shield and the spear were laid by looking, 2026-12-23** (issue #1131, the owner: "my character holds the
1h crossbow by the neck instead of correctly by the handle"). `tools/weapon_grip_pictures.py` shows the character standing and
running with a weapon in many placements at once, and `tools/reapply_bug_batch_13_workbook.py` writes the chosen ones:

| Base | Grip X, Y, Z | Pitch, Yaw, Roll | Why |
|---|---|---|---|
| Crossbow, Two-Handed Crossbow | 18, 0, 0 | -90, -90, 0 | held at the trigger; it points where a blade points, its bow level |
| Shield | -8, -4, -8 | -45.8, -163.4, 82.3 | its outer face away from the body while standing, forward while running; the arm behind it |
| Spear | 0, 0, 90 | 0, 0, 0 | 90 cm of shaft behind the hand, 154 before it |

The Axe, the Greataxe and the Staff were looked at in the same pictures and stay as they were. A staff laid upright would run
along the forearm and not through the fist. In the left hand a crossbow points forward and inward, as every blade there does.
The Two-Handed Crossbow was looked at again on 2026-12-24 at 1.15, 1.40 and 1.75, standing, running and attacking, and 1.40
was chosen. Correcting one is a change to six cells of the sheet and no rebuild.

## Where it attaches

**`SK_Mannequin` already ships the sockets and neither had to be authored.**

| Socket | Bone |
|---|---|
| `HandGrip_R` | `hand_r` |
| `HandGrip_L` | `hand_l` |

It also carries `weapon_r_muzzle` on a `weapon_r` bone, for the firearm animation
sets this project does not use.

`ECataclysmGearSlot::Weapon1` draws in the right hand and `Weapon2` in the left.

**A two-handed weapon draws in the right hand only, and that is a limitation
rather than a decision.** `UCataclysmEquipmentComponent` puts a two-handed weapon
in Weapon1 and blocks Weapon2, so the left hand is empty. Making both hands hold
it needs a two-handed grip pose, and there is none in anything this project owns.

## The Paragon packs hold no weapons to borrow

Asked by the project owner on 2026-09-01. Checked across all six packs already in
`game/Content/`: every hero's weapon is skinned into the hero's own body mesh
rather than being a separate asset.

| Pack | Mesh assets under `Characters/**/Meshes/` | What they are |
|---|--:|---|
| ParagonGrux | 14 | `Grux`, six skin variants, shadow and extents proxies |
| ParagonSevarog | 8 | `Sevarog`, skin variants, proxies |
| ParagonCountess | 11 | `SM_Countess`, skin variants, physics assets |
| ParagonRampage | 12 | `Rampage`, variants, and `SM_Rock_To_Hold` |
| ParagonIggyScorch | 12 | `IggyScorch`, skin variants, proxies |
| ParagonMinions | 56 | minion bodies |

**`SM_Rock_To_Hold` is the only separately-held prop in all six packs**, and it is
the rock `ACataclysmBruteCharacter` already carries. When Epic did ship a
holdable prop they named it plainly and put it in the hero's mesh folder, and
there is exactly one of them. Searching for standalone sword, axe, hammer or
blade meshes returns only visual-effect shapes — `SM_Countess_SwordAbstractMesh`
and `SM_Sevarog_WeaponEnergy` are particle meshes, not weapons.
