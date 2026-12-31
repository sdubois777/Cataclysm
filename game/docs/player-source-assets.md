# Source art for the player character

Which asset gives the player a body, where it came from, and the animation
durations that constrain how the character can move and attack.

Written 2026-09-01 for issue #1124, which replaced the player's placeholder
cylinder and cone with the Unreal Mannequin.

**Everything measured here was read through the editor** on 2026-09-01 from the
assets in `game/Content/Characters/Mannequins/`, using the asset registry tags
and the `SequenceLength` property. It is not an estimate.

## Where these assets came from

They were copied out of the engine install, from

```
Engine/Templates/TemplateResources/High/Characters/Content/Mannequins/
```

**That folder is not a plugin and is not a mounted content root.** It is what
Unreal copies into a project made from the Third Person template. The editor
cannot see anything in it until it is copied into a project, so referencing it
where it sits is not an option.

**The copy was an ordinary file copy, with no path fixing.** Every asset in that
folder already records `/Game/Characters/Mannequins/...` as its own package path,
so copying the files to `game/Content/Characters/Mannequins/` put them where they
already believed they were and every reference between them stayed intact.

### Why not the MoverExamples plugin

`Engine/Plugins/Experimental/MoverExamples/Content/Characters/Mannequins/` holds
a second copy of the Mannequin, and issue #1124 was originally written against
it. It is the worse source for three reasons.

1. **It is an experimental plugin that is not enabled here.** Using it meant
   enabling the plugin, restarting the editor, copying, disabling it and
   restarting again. The template resources need none of that.
2. **Its animation Blueprint cannot drive this character.** `ABP_Manny` casts its
   owner to `MoverExamplesCharacter` and reads a `CharacterMoverComponent`. This
   project does not use the Mover plugin, so that cast fails and the blend space
   receives no speed. `ABP_Unarmed`, in the template resources, casts to plain
   `ACharacter` and reads the standard `UCharacterMovementComponent`, which is
   what `ACataclysmPlayerCharacter` is and has.
3. **It ships no attack animations and one death clip.** The template resources
   ship four attacks and six deaths. See the tables below.

## What was copied, and what was left behind

47 assets, 58.4 MB, out of the 128 assets and 126 MB in the source folder.

| Taken | What it is |
|---|---|
| `Meshes/SK_Mannequin` | the Skeleton every clip below is bound to |
| `Meshes/SKM_Manny_Simple` | the body |
| `Materials/M_Mannequin`, `Materials/Manny/` | the master material and its two instances |
| `Textures/Manny/`, `Textures/Shared/` | the Manny texture set and the logo |
| `Rigs/PA_Mannequin` | the physics asset the mesh names |
| `Rigs/CR_Mannequin_FootIK` | the Control Rig `ABP_Unarmed` runs for foot placement |
| `Anims/Unarmed/ABP_Unarmed` | the animation Blueprint |
| `Anims/Unarmed/ABP_Player` | our copy of it, which the player and its copies play since 2026-12-22: the legs walk on while a clip plays above the hips (`tools/generate_player_animation.py`) |
| `Anims/Unarmed/BS_Idle_Walk_Run` | the locomotion blend space |
| `Anims/Unarmed/MM_Idle`, `Walk/`, `Jog/` | idle and eight directions each of walk and jog |
| `Anims/Unarmed/Jump/` (three of five) | `MM_Jump`, `MM_Fall_Loop`, `MM_Land` |
| `Anims/Unarmed/Attack/` | four attack clips, for issue #1126 |
| `Anims/Death/` | six death clips |

| Left behind | Why |
|---|---|
| `Meshes/SKM_Quinn_Simple`, `Materials/Quinn/`, `Textures/Quinn/` | the second template body. Nothing uses it. Issue #931, which adds appearance choices at character creation, is what might. |
| `Anims/Pistol/`, `Anims/Rifle/` | firearm sets. This game has no firearms. |
| `Anims/Unarmed/Jump/MM_Dash`, `MM_WallJump` | there is no dash and no wall jump. `MM_Dash` also names `/Game/Common/Animations/MM_Dash_Forward`, which the template does not ship. |
| `Rigs/CR_Mannequin_Body`, `Rigs/CR_Mannequin_Procedural` | animation-authoring Control Rigs, 15.8 MB together. `CR_Mannequin_Body` names three `/Game/Developers/Jeremie/...` assets the template does not ship. |

### The references that dangle, and why none of them matter

Seven package paths are named by the copied assets and are not present. All seven
are editor-only preview or source links, and none is loaded at run time.

| Reference | Named by | What it is |
|---|---|---|
| `Animations/EditableAnimations/LS_Attack_01` … `LS_ChargedAttack` | the four attack clips | the Level Sequences the clips were baked from. **Missing from Epic's own folder too**, so this is the shipped state and not something the trimming caused. |
| `Meshes/SKM_Manny` | the four attack clips | the mesh they were previewed on. Also missing from Epic's folder. |
| `Meshes/SKM_Quinn_Simple` | the eight jog clips | the mesh they were previewed on. Left behind deliberately. |
| `Rigs/CR_Mannequin_Body` | `SKM_Manny_Simple` | the mesh's `DefaultAnimatingRig`, a soft pointer the editor resolves only when somebody opens the mesh in animation mode. Left behind deliberately. |

## The folder shape does not follow `content-layout.md`

`game/docs/content-layout.md` says to group by subject rather than by asset type,
and specifically that there should be no `Meshes/`, `Textures/` or `Materials/`
folders.

**This folder has all three, and cannot not have them.** The assets record their
own package paths, so the layout is fixed by the files: moving `SK_Mannequin` out
of `Meshes/` breaks every clip bound to it and every material reference. The
alternative is renaming 47 assets by hand and re-pointing every reference, which
buys a tidier path and nothing else. `content-layout.md` records this exception.

## The body

| | |
|---|---|
| Skeletal mesh | `SKM_Manny_Simple` |
| Triangles | 92,178 |
| Vertices | 48,705 |
| Bones | 89 |
| Levels of detail | 3 |
| Skeleton | `SK_Mannequin` |
| Physics asset | `PA_Mannequin` |

For scale, the seven vertical slice enemies run from 9,786 triangles (The Imp) to
92,562 (The Hellhound), so the player is at the top of the range the game already
draws.

## The MetaHuman bodies that are to replace the mannequin

Written 2026-12-30. **Not in the game yet**: this is where they come from and how to make them again. The game keeps the
skeleton `SK_Mannequin` and every clip bound to it. Each build becomes a skeletal
mesh on that skeleton. When this was written, bodies and heads had come out as FBX, and the script below had not run yet:
whether the skin textures come out as files too is not known before it has.

They are made on this machine with the MetaHuman plug-in that ships with Unreal Engine 5.9, without signing in at Epic
and without a download:

```bash
python tools/metahuman_bodies.py --project C:/<a built checkout>/game/Cataclysm.uproject --folder C:/pc1_shots/bodies
```

It starts the editor once, without a build, and ends itself after at most eight minutes. `steps.txt` in that folder says
what worked, and `bodies.json` holds the measured numbers: every joint against `SKM_Manny_Simple`, every body
measurement, every texture with its size, and the values of the materials.

**No file of a MetaHuman goes into git, and no picture of one.** This repository is public. The script refuses a folder
inside a repository, and `game/Content/PlayerBodies/`, where the finished meshes will lie, is in the block of
`.gitignore` that `tools/third_party_content.py` reads.

| Build | Face from the preset | Chest | Waist | Hip | Upper arm | Neck | Thigh | Across the shoulders |
|---|---|--:|--:|--:|--:|--:|--:|--:|
| Man, lean | Lorenzo | 94 | 76 | 93 | 32 | 38 | 54 | 37 |
| Man, athletic | Bruce | 106 | 81 | 101 | 36 | 41 | 59 | 39 |
| Man, heavy | Jorge | 122 | 105 | 115 | 42 | 44 | 68 | 42 |
| Woman, lean | Jelena | 86 | 66 | 92 | 27 | 31 | 52 | 32 |
| Woman, athletic | Ada | 94 | 72 | 99 | 31 | 34 | 58 | 35 |
| Woman, heavy | Grace | 106 | 90 | 113 | 35 | 36 | 66 | 36 |

The measures are in centimetres at the mannequin's height of 180.5 cm, and they are what a body has to reach, not what
it is told: the plug-in takes three shape values (masculine to feminine, fat, muscularity), and the script searches the
three that come nearest, reading the measures back from the plug-in after every try. Waist and upper arm count double.
`bodies.json` has target, reached and values for each build, and names every measure that is more than 3 cm off. The
first bodies, of 2026-12-30, were set by the three values alone, and the women came out with a waist of 43 and 49 cm:
too thin for people who fight in plate. The preset's make-up is taken off. The joints are not moved by the plug-in (its
length constraints moved nothing): `tools/models/player_bodies.py` puts them on the mannequin's in Blender, from the
mannequin's rest pose that the script writes beside the bodies. The hair of each build is in `HAIR` in the script.

### The bodies of the sliders for weight and muscle

Written 2026-12-31. **Not in the game yet.** A character's body is to be set by two sliders, weight and muscle, and the
game mixes five bodies of a sex point by point: the middle one, and one end of each slider on each side. Those five are
not told to the body tool by measures any more. Bodies told that way came out with ribs 1.4 to 1.6 as wide as deep on
the thin women, and with a line from waist to hip that did not change together.

```bash
python tools/metahuman_bodies.py --project C:/<a built checkout>/game/Cataclysm.uproject --folder C:/pc1_shots/bodies --shapes S
```

- **Thin, normal and heavy are Epic's own ready-made people of the plug-in.** Their files are read out of the engine's
  folder when the command runs and the tool's own body is fitted onto each; nothing of them is copied here.
- **Muscle is a difference.** A base body, one with much and one with little muscle are told to the tool, and what
  they differ by is laid onto Epic's normal person. The middle body carries 0.3 of the difference for much muscle.
- **A woman's thin and normal body carry more bust**, taken the same way from two more told bodies.
- **Every face keeps one skull.** The tool gives each told body a head of another size (a crown 0.25 to 0.34 cm higher
  or lower over the ears), which a slider would have turned into a skull that grows and a hairstyle that does not fit.
  Each end wears its face's own head as one stiff piece, moved and never turned or scaled; only the neck bends, evenly,
  down to the body's rim, and the body alone is scaled so that the sex's first face stands 180.5 cm.

- **The face has a soft change of its own**, because every end wears the same face: cheeks, jaw and under the chin are
  up to 8 mm fuller on the heavy body and up to 3.5 mm hollower on the thin one, and the jaw 1 to 1.5 mm with muscle.
  Nothing behind the ears or above the cheekbones moves.

The editor starts once, for both sexes and all six faces, and `tools/models/player_slider_ends.py` then does the sums
and writes `shapes/<Sex>_ends.npz`: five bodies, and a head of each of the sex's three faces on each of them.
`python tools/models/player_sliders_check.py C:/pc1_shots/bodies` measures them at the nine places where each slider
stands at an end or in the middle, and says which of six rules hold: a woman's ribs 1.10 to 1.35 as wide as deep; waist,
7.5 and 15 cm under it, and hip all growing with weight; none of them more than 2.0 cm smaller with more muscle; a
man's hip at most 1.27 of his waist at the middle and narrower than a woman's at every place; the neck's seam closed
within 0.02 cm; and the crown moving less than 0.1 cm against the ears. `tools/tests/test_player_sliders_check.py`
holds the same rules to the files on this machine and reports a skip where there are none.

`tools/models/player_slider_bodies.py` (in Blender) then puts both bodies and the six heads onto the game's skeleton and
writes them to `<folder>/game` as FBX, four levels each, with the morph targets `Weight_Low`, `Weight_High`,
`Muscle_Low` and `Muscle_High`. The sums hold the finest level only and no joints, so the coarser levels are laid on the
finest skin and go where it goes, and the joints are the told bodies' own, summed the same way. **The files of Epic's
ready-made people hold no joints that can be used** (the tool fits its skin onto them and leaves the bones elsewhere):
theirs are those of the told body of the same build, taken along with the skin round each joint.

**The drawing is the shape, and a joint is only a place to turn about.** The first bodies were laid onto the mannequin's
joints bone by bone. Its collar bones lie 1.3 cm higher and its head's joint 3.3 cm lower than the middle man's, so he
lost 4.6 cm of neck and his shoulders stood at his mouth. What the script does instead:

- **One skeleton for all five, which no slider moves**: the mannequin's, with seven bones of another length, so that
  the shoulder joints stand as wide and as high, and the head's joint as high, as the middle body's own. Only a length
  shows in movement: `SK_Mannequin` takes every bone's place out of the clip and scales it by the mesh's own length
  ("AnimationScaled"; only the root, the balls of the feet and the bones that lead a hand or a foot do otherwise), so a
  bone's direction is always the clip's. The spine, the legs and the arms' lengths stay the mannequin's.
- **The middle's trunk, collar bones, neck and head keep the shape they were drawn in**: their skin is moved onto the
  skeleton and never turned or stretched to meet a joint. Only the skin of an arm, a leg, a hand or a foot is turned to
  where the skeleton holds that bone at rest. The soles stand on the floor.
- **An end is the middle's skin with the drawn difference laid on.** At its shoulders and hips it is as it was drawn,
  wherever its own joints would lie; from under the armpit and the groin down the difference is taken out again, so
  that elbows, knees, hands and feet lie on the middle's joints. Both hands keep their distance for a two-handed grip,
  the feet their place on the floor and the skull its place on its joint, wherever the sliders stand.

The record `slider_bodies.json` holds, for all five ends, the neck, the shoulders' height and width, the chest at
three heights and the upper arm, each measured at the same points of skin in the drawing and on the skeleton. The
script names every one that is further from the drawing than `LIMITS_OF_SHAPE` allows (0.5 to 1.0 cm) under "outside
the limits", and `tools/tests/test_player_slider_bodies.py` holds the record on this machine to that list being empty.

## The death clips

Drawn at random per death by `ACataclysmPlayerCharacter::PlayDeathAnimation`,
through `UCataclysmEnemyDeath::ClipToPlay`, which is the same picker the enemies
use.

| Clip | Seconds | Root motion |
|---|--:|:-:|
| `MM_Death_Front_01` | 1.1000 | no |
| `MM_Death_Front_02` | 1.1333 | no |
| `MM_Death_Front_03` | 0.9333 | no |
| `MM_Death_Back_01` | 1.1000 | no |
| `MM_Death_Left_01` | 0.9667 | no |
| `MM_Death_Right_01` | 1.1000 | no |

**None of them carries root motion**, so the body falls where it stood rather
than sliding.

**The longest is 1.1333 seconds and the player lies dead for 3.** That gap is why
the death clip is played straight onto the mesh component in single-node mode
rather than as a montage through the animation Blueprint's `DefaultSlot`: a
montage blends back out to the locomotion graph when its clip ends, so the corpse
would stand up in an idle pose and wait there for nearly two seconds.
`ACataclysmPlayerCharacter::Revive` puts the animation Blueprint back.

**Direction is not used.** Six clips cover front, back, left and right, and
nothing carries the direction a killing blow came from, so the clip is drawn
rather than chosen. Choosing would need the hit direction carried into the death
path, which is the same thing `UCataclysmEnemyDeath::ClipToPlay` records as not
being possible for enemies either.

## The attack clips

**Three of the four are cycled through whenever the character uses any skill**,
including the basic attack. Issue #1126.
`ACataclysmPlayerCharacter::PlayAttackAnimation` plays them through the animation
Blueprint's `DefaultSlot`, so a swing blends over the locomotion graph rather
than replacing it. Two measurements from them constrain how, and both are dealt
with in that function rather than left as surprises.

| Clip | Seconds | Root motion | Cycled? |
|---|--:|:-:|:-:|
| `MM_Attack_01` | 1.0000 | **yes** | yes |
| `MM_Attack_02` | 1.0000 | **yes** | yes |
| `MM_Attack_03` | 1.6667 | **yes** | yes |
| `MM_ChargedAttack` | 1.8333 | **yes** | **no** |

**Cycled in order rather than drawn at random**, unlike the death clips. The
difference is how often they are seen: a death happens once, so a random draw
stops two deaths in a row looking identical, while a basic attack fires every two
thirds of a second and a random draw over three clips repeats one about a third
of the time, which reads as the animation sticking.

**`MM_ChargedAttack` is deliberately not cycled.** At 1.8333 seconds it is nearly
three times a fast weapon's swing interval, so putting it in an attack that fires
by itself would mean playing it at close to triple speed. It is kept in the
repository for a skill that deserves a heavier swing.

### Every clip is longer than the interval it has to fit inside

Attack speed in `game/Data/ItemBases.csv` runs 1.2 to 1.5 swings a second, which
is an interval of 0.833 down to 0.667 seconds. The shortest clip is 1.0 second,
so even the fastest attack clip is 1.2 to 1.5 times too long.

**The clip is played faster rather than cut short.** The rate is the clip's
length divided by the swing interval, floored at 1 so a clip is never stretched,
and capped at 2.5. That is the rule
`ACataclysmAbyssalWardenCharacter::PlayOneShot` already follows: never slower
than authored, only faster, and only when it must be. Stretching a short clip
across a long window was tried on the Brute and read as slow motion.

**The cap exists because attack speed has no design ceiling.** Affixes and
passives raise it and nothing caps it, so a character stacked far enough would
otherwise ask for a swing at many times speed. Past 2.5 the animation stops
keeping up with the damage rather than turning into a blur.

### Where the damage lands, and how it is timed

**Damage waits for the swing to connect, as of 2026-09-01.** Issue #1133. Until
then it was applied in the frame the ability activated, which is the start of the
clip, while the swing's own impact is a third to a half of the way through it, so
a hit registered before the weapon appeared to connect.

**How it works now.** Each clip carries a `UCataclysmSwingConnectsNotify` marker
on a notify track named `Cataclysm`, placed by `tools/place_swing_markers.py`.
`ACataclysmPlayerCharacter::PlayAttackAnimation` reads where the marker sits and
divides by the play rate it is about to use, and leaves the answer for
`UCataclysmSkillTemplate::WhenTheSwingConnects` to schedule against.

**The marker's position is read, not waited for**, and that is deliberate:

- It works in a world that is never ticked, which is every automation test here.
- It works with no art at all, where it falls back to zero and the blow lands at
  once, exactly as it did before.
- It is the same number either way. A notify's time is a position inside the
  clip, and a montage advances that position by real time multiplied by the play
  rate, so the wall-clock moment is the position divided by the rate.

**It scales with attack speed for free**, because the play rate is what already
carries attack speed.

**Three of the eight skill shapes wait**: the melee strike, the projectile
release and the curse. The other five do not land a blow at the moment a weapon
connects, so deferring them would delay things that are not swings.

**Whether it looks right has not been checked by anybody.** The automation
command passes `-nullrhi`, so no test run can see a swing. Somebody has to play
it.

Issue #784 records the same problem one step earlier for enemies: three
telegraphed basic attacks land damage 0.46 to 1.14 seconds away from where the
animation strikes. **That is still open.** Their clips are in the ignored Paragon
folders, so a marker on one would never be committed; the route for those is a
small Animation Montage in `game/Content/Enemies/<Cataclysm>/<Enemy>/`, which is
tracked, carrying the marker on its own notify track.

#### When each clip strikes, measured

Measured 2026-09-01 by `tools/measure_attack_impact.py`, the same script and the
same three rules used for the thirteen enemy clips under issue #784. **None of
the four clips carries an animation notify**, so every figure is read from the
pose.

**Read the caveat before the numbers: the script refused two of the four.** It
computes three independent answers per clip and reports disagreement rather than
choosing between them. On `MM_Attack_01` and `MM_Attack_02` all three disagree.

| Clip | Length | Peak speed | As a fraction | The three rules |
| :-- | --: | --: | --: | :-- |
| `MM_Attack_01` | 1.0000 | 0.3708 s | 37.1% | **disagree**, spread 0.5000 s |
| `MM_Attack_02` | 1.0000 | 0.3458 s | 34.6% | **disagree**, spread 1.0000 s |
| `MM_Attack_03` | 1.6667 | 0.7847 s | 47.1% | two agree at 0.7535 s (45.2%) |
| `MM_ChargedAttack` | 1.8333 | 1.0771 s | 58.8% | two agree at 1.1115 s (60.6%) |

**The control is the strongest result here, and it passed.** The same rules run
on `MM_Idle`, which strikes nothing, find a peak of 9 cm/s. The four attack clips
peak at 883 to 2396 cm/s, a factor of about 100 to 260. So the method can tell a
swing from a standing pose on this rig, which is what the control exists to
establish.

**Why two of the three rules do not apply to these clips.** "Furthest reach from
the pelvis" and "lowest point" were written for a weapon swing and a downward
blow. These are unarmed clips, and the giveaway is that furthest reach lands on
0.0000 s, the very first sample, for `MM_Attack_02` and `MM_Attack_03`. That is a
rule returning nothing rather than a rule returning an answer.

**Peak speed is the rule that applies, and it has separate corroboration.** On
`MM_Attack_01` the `hand_r` and `weapon_r` bones peak at the same sample, 0.3708
s, at 2015 and 2029 cm/s. Two bones agreeing to the sample is evidence the
three-rule test could not give.

**`MM_Attack_02` may be two motions rather than one.** Its `hand_l` peaks at
0.3958 s (2011 cm/s) and its `hand_r` at 0.3458 s (1739 cm/s), a twentieth of a
second apart at comparable speeds. If it is a left-then-right movement, a single
strike moment will be wrong for one of the two halves.

**Nobody has looked at these clips yet.** The automation command passes
`-nullrhi`, so no test run can show what a swing looks like. The figures above
are arithmetic on bone positions, and they need an eye on them before they are
trusted as the moment a blow lands.

### Root motion is switched off

**All four carry root motion**, unlike the death clips, and a
`UCharacterMovementComponent` takes root motion from montages by default. Left
alone, every basic attack would shove the character a step forward — several
times a second, at whatever happens to be in reach.

`ACataclysmPlayerCharacter::PlayAttackAnimation` clears
`bEnableRootMotionTranslation` and `bEnableRootMotionRotation` **on the montage**
rather than on the movement component, because the movement component's setting
is global to the character and would disable root motion for anything else that
ever wants it.

## The locomotion clips

`ABP_Unarmed` drives these through `BS_Idle_Walk_Run`, blending by speed and
direction. Nothing in this project's C++ touches them; the animation Blueprint
reads the movement component directly.

| Clip | Seconds | Root motion |
|---|--:|:-:|
| `MM_Idle` | 7.5667 | no |
| `MF_Unarmed_Walk_Fwd` | 1.5000 | yes |
| `MF_Unarmed_Jog_Fwd` | 1.7667 | yes |

Eight directions exist for both walk and jog. The root motion on them is not
applied: `UCharacterMovementComponent` defaults to taking root motion from
montages only, so the character moves at the speed its `MovementSpeed` attribute
sets and the blend space only chooses the pose.
