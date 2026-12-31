# Source art for the equipped weapon

## Our own models, since 2026-12-31

**Every weapon base gets a model of its own, made from nothing by our own scripts**, on the owner's word: "2d/3d models for
the rest of the gear". Until then all five bases of a type were drawn with the type's one mesh.

Seventy models of fourteen types, five each. **The bought pack "Dark Fantasy Weapons" (`game/Content/Medieval_Weapons/`, not in git) is
drawn nowhere any more**: the arrow and the bolt that skills shoot are ours too, and the package no longer cooks its folder.

- **Where they lie:** `/Game/Models/Weapons/<Type>/SM_Weapon_<Base>`, with `MI_Weapon_<Base>` and three textures. All share
  the material `/Game/Models/Weapons/M_Weapon_Made`.
- **How each is held:** the middle of the right hand's grip is the origin, +Z runs to the tip, the edge lies along X, and the
  size is true. So the table's Scale is 1 and its six grip figures are 0 for every one of them but the shields.
- **A shield is made upright**, its face to -Y as Blender counts, and its row lays it on the arm: pitch -45.8, yaw -163.4, roll 82.3, chosen on
  2026-12-23 from pictures of the character standing and running (issue #1131). Held at -8, -4, -8, by the strap at the forearm; the Buckler at
  0, -4, 0, by the bar behind its middle.
- **A crossbow** has its trigger at the origin, points along +Z and has its bow level.
- **A spear** has 90 cm of shaft behind the hand and 154 before it; the clips of War's Spear count on that (`tools/tests/test_war_spear_movements.py`).
- **A fist weapon lies round the hand** and is made for the right one, its knuckles toward -Y as Blender counts; `UCataclysmWeaponMeshes::GripFor`
  mirrors it for the left. No skill heats or throws it: `FCataclysmSkillBodies::WeaponInTheHand` answers nothing for it, as it did when a Fist drew
  nothing (until 2026-12-31). A character with no weapon at all shows bare hands.
- **A whip has two models of the same pictures.** `SM_Weapon_<Base>` is its coil, which a skill that plants, buries or throws it draws.
  `SK_Weapon_<Base>` has a row of 29 bones, and `CataclysmWhipRope.cpp` lets its lash drag on the floor; that is what the hand shows.
- **What is shot** lies in `/Game/Models/Weapons/Shots/`, along +X: `SM_Shot_Arrow`, `SM_Shot_Bolt`.
- **How they are made:** `tools/models/weapon_recipes.py` (blades), `weapon_recipes_hafted.py`, `weapon_recipes_far.py`, `weapon_whips.py`,
  `weapon_fists.py` and `weapon_shots.py` say what each weapon is, `weapon_kit.py` makes the parts and bakes
  the fine shape into the light one, `weapon_models.py` is the command. `tools/import_weapons.py` brings them in.
- **Their pictures** for the inventory come out of the same command; `tools/item_pictures.py collect` takes them into
  `game/SourceArt/ItemPictures/` and `tools/import_item_pictures.py` makes the assets.
- **A skill that throws, plants or lodges the weapon draws the one that is worn** (`UCataclysmWeaponMeshes::WornAs`). Its
  tags name the type alone, so a Kris left in an enemy would otherwise be a plain dagger. Of two different weapons of one type it is
  the one in the hand that throws. **Four things are no weapon of the player's and keep what they drew:** War's Skirmish flies
  `SM_War_ThrownSword` (`CataclysmWarLooks.cpp`), and a wood of raised weapons (`ACataclysmSkillModel::RaiseAWood`), the spear of
  Death's devices (`CataclysmSkillVisualsDeathSpear.cpp`) and the banner on a grave (`CataclysmDeathGraves.cpp`) draw the type's first.

## Before 2026-12-31

Written 2026-09-01 for issue #1125, which drew a weapon in the player's hand for the first time. Fourteen meshes were drawn then, eleven of them the
pack's and the Fist's none; a two-handed axe, hammer or sword was the one-handed mesh at 1.75 (issue #1130), and each mesh was held by a point measured
on it, after the owner had found "he's holding the greatsword by the tip.. instead of the handle" (2026-11-27). The measurements are in this file's
history. What still holds: **the character is 180.5 cm tall**, and a blade points along the hand's +Z.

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
