# Source art for the seven vertical slice enemies

Which imported asset plays each enemy, and the animation durations that constrain
how each one can attack.

The decision to use Paragon character packs rather than generating models is
recorded in `docs/DECISIONS.md`, the log of design decisions, under the
2026-08-06 heading "The seven vertical slice enemies are cast from the free
Paragon character packs". This file is the lookup table that decision implies.

**Everything here was measured on 2026-08-07** from the assets in
`game/Content/`, by reading the `SequenceLength` and `Triangles` asset registry
tags through the editor. It is not an estimate.

## The packs

Six free Paragon packs, imported 2026-08-07, 17.31 GB total.

Four creature packs bought on Fab were added on 2026-11-26 (Wraith, Alien5Remake, Lich, PsykerEpic), measured the same day as .uasset counts and folder sizes on disk; the owner chose to keep them out of git as the Paragon packs are. A fifth, `AbsorbtionFX/` (10 visual effects, 70 assets, 0.16 GB), is an effects pack, not an enemy, and is excluded from git without a row here.

Two more creature packs from the owner's second Fab batch of 2026-11-26 were measured the same way that day, and are kept out of git with the rest of that batch: `ASCTeuthisan/` (one tentacled alien creature, `SK_Teuthisan_rig_v001`, with crawl, death, idle and stand animations, and a Megascans cave map; saved by engine 5.6) and `ZombieAnimationPack/` (64 zombie animations for the Unreal mannequin skeleton, in both its UE4 and UE5 forms, with no zombie model of its own; saved by engine 5.0). The same batch's fourteen environment, effects, material and weapon packs are excluded from git without a row here; the catalogue of all sixteen, with sizes, asset counts and a proposed use for each, was written for the coordinating session on 2026-11-26.

Six more free Paragon packs play War's creatures (`docs/Proposal_War_Creatures.md`, the owner's picks of 2026-12-04):
Terra, Sparrow, Feng Mao, Murdock, Serath and Kwang. Measured on 2026-12-10 from a copy of the main checkout's folders,
as .uasset counts and bytes on disk in GiB, the unit the rows above are in (`ParagonSevarog/` is 1,448,860,252 bytes,
1.35 GiB, and 1,067 .uasset files). Slice 1a dresses the first three, and slice 1b the other three.

The Void's Cataclysm boss, the Void Nexus, wears `ParagonMinions/Characters/Minions/Prime_Helix`, a golem of the Minions
pack that also dressed the Corrupted Sentinel until 2026-12-23 (the owner's pick of 2026-12-21, "larger, black and purple"):
the mesh `Meshes/Prime_Helix` and, in `Animations`, the clips `Idle`, `Death`, `Attack_Special_1`, `_2` and `_3`,
`Primary_Fire`, `Spawn` and `Hitreact_Fwd`, `_Bwd`, `_Left` and `_Right`. Its material folder holds three materials, which
the game tints through their own parameters. The metal of its limbs is a fixed number in `M_Prime_Helix_Limbs_02`, so the
game also draws its own `Effects/M_EchoGhost` over every part but the eye, as a dark layer. Its size, 480 cm tall and 648 cm
wide, and the moment each attack's clip strikes were read in the editor by `tools/measure_prime_helix_clips.py` on
2026-12-21.

**Start the editor again after adding a creature's pack.** Since 2026-12-21 a body that is not on the disk is searched for
once and not again until the editor or the game is closed (`CataclysmArtLookup`), so an editor that created the creature
before its pack was there goes on showing the placeholder cylinder.

One more free Paragon pack, `ParagonGreystone/`, plays War's Cataclysm boss, the Warlord (`docs/Proposal_War_Cataclysm_Boss.md`,
the owner's pick of 2026-12-09): the White Tiger body `Skins/WhiteTiger/Meshes/Greystone_WhiteTiger`, its helm
`SM_Greystone_TigerHelm`, the clips in `Greystone/Animations`, and the Deflect effect `P_Greystone_Deflect_Looping`.
Its size and asset count are not measured here. `tools/tests/greystone_clip_names.txt` lists its 154 clips and their
lengths, read in the editor on 2026-12-11.

| Folder under `game/Content/` | Size | Assets |
|---|:-:|:-:|
| `ParagonMinions/` | 4.76 GB | 2,105 |
| `ParagonIggyScorch/` | 3.28 GB | 1,977 |
| `ParagonRampage/` | 3.25 GB | 1,751 |
| `ParagonGrux/` | 2.90 GB | 1,402 |
| `ParagonCountess/` | 1.78 GB | 2,727 |
| `ParagonSevarog/` | 1.35 GB | 1,067 |
| `Wraith/` | 1.17 GB | 317 |
| `Alien5Remake/` | 0.35 GB | 61 |
| `Lich/` | 0.24 GB | 79 |
| `PsykerEpic/` | 0.21 GB | 82 |
| `ASCTeuthisan/` | 1.91 GB | 113 |
| `ZombieAnimationPack/` | 0.25 GB | 122 |
| `ParagonTerra/` | 1.93 GB | 1,470 |
| `ParagonSparrow/` | 2.99 GB | 1,721 |
| `ParagonFengMao/` | 2.69 GB | 1,645 |
| `ParagonMurdock/` | 2.01 GB | 1,896 |
| `ParagonSerath/` | 2.02 GB | 1,527 |
| `ParagonKwang/` | 2.39 GB | 1,599 |

## Which asset plays which enemy

| Enemy | Skeletal mesh | Triangles | Bones |
|---|---|:-:|:-:|
| The Imp | `SK_Imp_1` to `SK_Imp_10`, our own, under `Models/Imp` | 7,540 to 7,730 | 31 |
| The Corrupted Sentinel | `SK_Sentinel`, our own, under `Models/Sentinel` | 19,898 | 37 |
| The Brute | `Rampage` | 52,174 | 207 |
| The Succubus | `SM_Countess` | 78,957 | 126 |
| The Abyssal Warden | `GruxMolten` | 82,225 | 96 |
| The Gatekeeper | `Sevarog` | 85,163 | 155 |
| The Hellhound | `SK_Hound_Starved`, `_Heavy`, `_Ram`, `_Long`, our own, under `Models/Hellhound` | 14,126 to 14,446 | 31 |

**War's six wear a skin each, and their triangles and bones were not measured.** Every Paragon skin is a skeletal mesh
of its own on the hero's skeleton (read from each mesh asset's skeleton reference, 2026-12-10), so the hero's clips
play on any of them. The Shieldbearer's is Terra's default mesh, which is not in a skin folder: its saved thumbnail
shows silver armour, the owner's "silver", and the coordinating session chose it on 2026-12-10. The other five are
guesses at the owner's description until the owner confirms them; the coordinating session accepted slice 1b's three
as labelled guesses on 2026-12-10. The saved thumbnails misreport colour at least once (`Serath_Gold` draws grey), so
none of them settles a colour:

| Enemy | Skin worn | The owner asked for | The other candidate |
|---|---|---|---|
| The Shieldbearer | `Terra/Meshes/Terra` (the default mesh) | Terra, silver | `Skins/GryphonKnight`, `Skins/MountainForge` (both blue-steel) |
| The Archer | `Sparrow/Skins/Rogue/Meshes/Sparrow_Rogue` | Sparrow, black cloak | `Skins/Raven` |
| The Legionary | `FengMao/Skins/Tier_2/RoyalGuard/Meshes/RoyalGuard` | Feng Mao, golden armour | `Skins/Tier_1/Winter2016` |
| The Gunner | `Murdock/Skins/CS_MatteBlack/Mesh/Murdock_SF` | Murdock, all black | `Skins/Tier2/Corrupt`, `Skins/Tier2/Merc`, `Skins/Tier_1_5/Shogun` |
| The Diver | `Serath/Skins/Tier1/Serath_Future/Meshes/Serath_Future` | Serath, mostly grey | `Skins/Tier1/Serath_Frost`, `Skins/Tier1/Serath_Gold` |
| The Centurion | `Kwang/Skins/Tier2/Kwang_Manbun_Zombie/Meshes/KwangFrostwalker` | Kwang, all grey | `Meshes/KwangAlbino` (the proposal's guess, drawn dark with gold), `Skins/Tier2/Kwang_Manban` |

**The two soldiers who pull Supply Lines' wagon wear `Greystone/Skins/Tough/Meshes/Greystone_Tough`** (2026-12-24), a
bare-headed man in plain steel and grey-brown cloth; his sword and shield are hidden. They are a picture and no creature.
Refused before him: `FengMao/Skins/Tier_1/Winter2016/Meshes/FengMaoWinter`, a Christmas costume with green skin and snow,
and `FengMao/Meshes/FengMao_GDC`, which has purple skin and gilded armour.

**The Void's Rift Duelist wears `Alien5Remake/Mesh/SK_Alien5Remake`** (step 5a of the Void plan, 2026-12-21), in the
skin its mesh is saved with, the third of the pack's three; nobody has chosen between them. 93 bones, a sword in each
hand, 187.6 cm tall; its triangles were not counted. Its section below says how it was read.

**The Void's Voidling wears bodies of our own in play, and `Dusk_Minions/Meshes/Minion_Lane_Melee_Dusk` while
`Cataclysm.OwnBodies` is 0** (step 5b of the Void plan, 2026-12-21), the
pack's Dusk version of the minion the Imp wore until 2026-12-23, at 0.7 of the size it was authored. No other creature wears a Dusk minion.
Its triangles and bones were not counted.

### Three of these models carry cloth, and no enemy simulates it

`Rampage`, `SM_Countess` and `GruxMolten` each carry a cloth asset: their
`.uasset` name tables contain `ClothConfig`, `ClothConstraintSetup` and
`ClothCollisionData`, read on 2026-09-10. None of the other four models does,
and neither does the player's `SKM_Manny_Simple`.

**Searching a model for `ClothingAssetCommon` finds nothing** in any of these
packs, so that string is not the way to tell whether a model carries cloth.

**Every enemy has cloth switched off**, in the `ACataclysmEnemyCharacter`
constructor, so the cloth parts of the Brute, the Succubus and the Abyssal
Warden move with their animation rather than swinging. With cloth simulating,
the renderer crashed the editor during a Horde run, issue
[#1545](https://github.com/sdubois777/Cataclysm/issues/1545). The project
owner's ruling is in `docs/DECISIONS.md` under the 2026-09-10 heading "No enemy
simulates cloth".

## The four clips each creature flinches with

Issue [#745](https://github.com/sdubois777/Cataclysm/issues/745). A creature
struck by a landed blow plays the clip for the side the blow came from. Each
creature names its four in its constructor through
`ACataclysmEnemyCharacter::SetHitReactionClipsIn`, in the order front, back,
left, right, and `tools/tests/test_a_struck_enemy_flinches.py` holds this table
and the code together.

**Listed on 2026-11-02 from the file names in the main checkout's
`game/Content/`**, by a directory listing and not through the editor. Every one
of the 28 files exists there.

| Enemy | Folder under `game/Content/` | Front | Back | Left | Right |
|---|---|---|---|---|---|
| The Brute | `ParagonRampage/Characters/Heroes/Rampage/Animations` | `HitReact_Front` | `HitReact_Back` | `HitReact_Left` | `HitReact_Right` |
| The Abyssal Warden | `ParagonGrux/Characters/Heroes/Grux/Animations` | `HitReact_Front` | `HitReact_Back` | `HitReact_Left` | `HitReact_Right` |
| The Imp | `Models/Imp/Clips` | `Imp_Struck_Front` | `Imp_Struck_Back` | `Imp_Struck_Left` | `Imp_Struck_Right` |
| The Corrupted Sentinel | `Models/Sentinel/Clips` | `Sentinel_Struck_Front` | `Sentinel_Struck_Back` | `Sentinel_Struck_Left` | `Sentinel_Struck_Right` |
| The Hellhound | `Models/Hellhound/Clips` | `Struck_Front` | `Struck_Back` | `Struck_Left` | `Struck_Right` |
| The Gatekeeper | `ParagonSevarog/Characters/Heroes/Sevarog/Animations` | `Hitreact_Front` | `Hitreact_Back` | `Hitreact_Left` | `Hitreact_Right` |
| The Succubus | `ParagonCountess/Characters/Heroes/Countess/Animations` | `Hitreact_Fwd` | `Hitreact_Bwd` | `Hitreact_Left` | `Hitreact_Right` |
| The Lich | `Lich/Animations` | `Anim_Hit1_Lich` | `Anim_Hit1_Lich` | `Anim_Hit2_Lich` | `Anim_Hit2_Lich` |
| The Shieldbearer | `ParagonTerra/Characters/Heroes/Terra/Animations` | `HitReact_Front` | `HitReact_Back` | `HitReact_Left` | `HitReact_Right` |
| The Archer | `ParagonSparrow/Characters/Heroes/Sparrow/Animations` | `HitReact_Fwd` | `HitReact_Bwd` | `HitReact_Left` | `HitReact_Right` |
| The Legionary | `ParagonFengMao/Characters/Heroes/FengMao/Animations` | `HitReact_Fwd` | `HitReact_Bwd` | `HitReact_Left` | `HitReact_Right` |
| The Gunner | `ParagonMurdock/Characters/Heroes/Murdock/Animations` | `HitReact_Fwd` | `HitReact_Bwd` | `HitReact_Left` | `HitReact_Right` |
| The Diver | `ParagonSerath/Characters/Heroes/Serath/Animations` | `HitReact_Front` | `HitReact_Back` | `HitReact_Left` | `HitReact_Right` |
| The Centurion | `ParagonKwang/Characters/Heroes/Kwang/Animations` | `Hitreact_Fwd` | `Hitreact_Bwd` | `Hitreact_Left` | `Hitreact_Right` |
| The Rift Duelist | `Alien5Remake/Animations` | `Anim_Gethit1_Alien5Remake` | `Anim_Gethit1_Alien5Remake` | `Anim_Gethit2_Alien5Remake` | `Anim_Gethit2_Alien5Remake` |
| The Voidling | `ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee` | `HitReact_Front` | `HitReact_Back` | `HitReact_Left` | `HitReact_Right` |

**Their lengths, in seconds**, read on 2026-11-02 from the `SequenceLength`
asset registry tag stored in each `.uasset` file's bytes -- the tag this file's
other lengths were read from through the editor, read here without it. Nothing in
the code holds one: a flinch plays at its authored speed and holds the body for
its own length, which is the only limit on how often a creature flinches.

| Enemy | Front | Back | Left | Right |
|---|:-:|:-:|:-:|:-:|
| The Brute | 0.8667 | 0.8667 | 0.8667 | 0.8667 |
| The Abyssal Warden | 0.8667 | 0.8667 | 0.8667 | 0.8667 |
| The Imp | 0.33 | 0.33 | 0.33 | 0.33 |
| The Corrupted Sentinel | 0.40 | 0.40 | 0.40 | 0.40 |
| The Hellhound | 0.33 | 0.33 | 0.33 | 0.33 |
| The Gatekeeper | 1.7667 | 1.9000 | 1.9667 | 1.5667 |
| The Succubus | 1.0000 | 1.0000 | 1.0000 | 1.0000 |
| The Lich | 0.9333 | 0.9333 | 1.0333 | 1.0333 |
| The Shieldbearer | 1.1667 | 1.1667 | 1.1667 | 1.1667 |
| The Archer | 0.6667 | 0.6667 | 0.6000 | 0.6000 |
| The Legionary | 0.6667 | 0.4667 | 0.6000 | 0.4667 |
| The Gunner | 0.6667 | 0.4667 | 0.6000 | 0.4667 |
| The Diver | 1.0667 | 1.4667 | 1.3333 | 1.3333 |
| The Centurion | 0.8000 | 0.8000 | 0.8000 | 0.8000 |
| The Rift Duelist | 0.9333 | 0.9333 | 1.0333 | 1.0333 |
| The Voidling | 0.6667 | 0.6667 | 0.6667 | 0.6667 |

**The Gatekeeper's are the longest by far, up to 1.97 seconds**, against its
3.0 second attack interval. A boss struck steadily would spend most of the
time between its attacks flinching. Nothing refuses it, because the rulings name
no exception for a boss; it is the first thing to look at in play.

**The Succubus's `Fwd` and `Bwd` are read as front and back**, the way the
other packs' `Front` and `Back` read. Whether the Countess pack means "struck
from the front" or "thrown forward" by `Fwd` has not been checked by eye. If a
blow from in front makes her lurch forward, the two are the wrong way round, and
it is the order of the two names in `ACataclysmSuccubusCharacter`'s constructor
that changes. **The same holds for every pack's `Left` and `Right`**: they are
read as the side the blow came from.

**The Hellhound's are there once for each of its four bodies**, as `Hound_<body>_Struck_Front` and so on. While it runs only its
neck and head play them.

**Not used:** the `Down_Minions` folder's `Ranged` and `Super` hit reactions,
which belong to minions no creature wears, `HitReact_FullBody_A` among them; and
`ParagonMinions/Characters/Buff/Buff_Black`, which no creature wears either.

## How big each one actually is

Reference-pose bounds read from each skeletal mesh through the editor, in
centimetres. **The width figures overstate the body**, because the reference pose
has the arms out: Rampage's 347 cm across X is its arm span, not its shoulders.
Height and the authored physics shapes are the trustworthy numbers.

| Enemy | Mesh height | Reference-pose X | Reference-pose Y |
|---|:-:|:-:|:-:|
| The Imp, until 2026-12-23 | 175.9 cm | 129.7 | 174.2 |
| The Corrupted Sentinel, until 2026-12-23 | 196.2 cm | 155.9 | 211.1 |
| The Succubus | 180.8 cm | 112.3 | 89.7 |
| The Hellhound, until 2026-12-24 | 212.5 cm | 81.0 | 225.2 |
| The Brute | 221.2 cm | 347.3 | 185.5 |
| The Abyssal Warden | 227.8 cm | 186.8 | 238.0 |
| The Gatekeeper | 311.1 cm | 206.9 | 307.1 |

**The Gatekeeper is 3.11 metres tall**, which is the design document's "towering"
as a measurement rather than an adjective. The Imp's own bodies stand 1.04 to 1.12
metres high.

### The Brute's authored collision

`Rampage_Extents`, the physics asset bound to the Rampage mesh, holds 11 bodies.
The relevant one:

| Bone | Shape | Radius |
|---|---|:-:|
| `spine_03` | Sphere | **82.1 cm** |

That is Epic's own answer to how wide the torso is, and it is 1.7 times the
0.48 m body radius the simulation assumes for every enemy except the Imp. It is
evidence for issue #366 and it is deliberately **not** used as the collision
capsule: see `game/Source/Cataclysm/Character/CataclysmBruteCharacter.h`, which
explains that an 82 cm capsule would put the Brute permanently outside its own
90 cm reach.

`GruxMolten` is a separate mesh, not a material applied to the base `Grux` mesh.
The base Grux is 46,920 triangles across 106 bones; the molten version is 82,225
across 96. Choosing the molten skin therefore changes the mesh, not just the
look. The pack also contains `GruxBeetleRed`, `GruxChestplate`, `GruxHalloween`,
`GruxQilin` and `GruxWarchief`.

Every character carries its own skeleton. Bone counts run from 39 to 207, so
nothing here shares an animation with anything else without retargeting.

## The timing constraint

Attack intervals come from `ARCHETYPES` in `sim/cataclysm_sim/enemy_stats.py`,
the file defining each enemy archetype's combat statistics. An enemy that attacks
every 0.9 seconds needs its whole attack to finish inside 0.9 seconds.

**The interval is the designed number and the animation is played to fit it**,
not the other way round. A clip longer than its interval is played faster, at
`clip length ÷ attack interval`. A clip shorter than its interval is played at
the speed it was authored at and the creature waits out the remainder; it is
never slowed down to fill the gap. That is not a rule invented for this table —
`ACataclysmBruteCharacter::PlayOneShot` and `MontageRateFor` already compute
exactly `FMath::Clamp(FMath::Max(1.0f, Length / Hold), MinimumPlayRate,
MaximumPlayRate)`. Issue #369 settled that it is the rule for every enemy;
`docs/DECISIONS.md` carries the reasoning and the shipped games it was checked
against, under the 2026-08-09 heading "An enemy's attack animation is played to
fit its designed attack interval".

**The play rate has a ceiling of 2.50.** That is `MaximumPlayRate` in
`game/Source/Cataclysm/Character/CataclysmBruteCharacter.h`, and it is a hard
limit rather than an opinion about how fast a clip may look: the engine clamps to
it, so a clip needing more than 2.50 is still longer than its interval after
being sped up, and the creature starts an attack it has not finished.

| Enemy | Interval | Shortest usable attack | Length | Play rate | Verdict |
|---|:-:|---|:-:|:-:|---|
| Imp | 0.9 s | `Imp_Swipe_1` | 0.80 s | 1.00 | Passes as made |
| Voidling | 0.9 s | `Attack_A_SetA` | 0.80 s | 1.00 | Passes as authored |
| Corrupted Sentinel | 1.0 s | `Sentinel_Bolt` | 1.00 s | 1.00 | Passes as made, with nothing to spare |
| Succubus | 1.0 s | `Primary_Attack_Normal` | 0.90 s | 1.00 | Passes as authored, by 0.10 s |
| Lich | 1.0 s | `Anim_Attack4_Lich` | 1.00 s | 1.00 | Passes as authored, with nothing to spare |
| Archer | 1.0 s | `Primary_Fire_Fast` | 0.60 s | 1.00 | Passes as authored |
| Legionary | 1.0 s | `Melee_A_Fast` | 0.60 s | 1.00 | Passes as authored |
| Hellhound | 1.1 s | `Bite_Left` | 0.90 s | 1.00 | Passes as made; `Bite_Right` is as long |
| Diver | 1.1 s | `Primary_Attack_A_Fast` | 1.40 s | **1.27** | Passes, sped up, under the 2.50 ceiling |
| Unburied | 1.1 s | `AS_Husk_Strikes` | 1.10 s | 1.00 | Passes as made, with nothing to spare; the clip of the player's own Husk, until its own body is made; no floor holds it before |
| Brute | 1.2 s | `Attack_Melee_A` | 0.97 s | 1.00 | Passes as authored, by 0.23 s |
| Rift Duelist | 1.2 s | `Anim_Attack3_Alien5Remake` | 0.40 s | 1.00 | Passes as authored |
| Wraith | 1.25 s | `Anim_Wraith_Scythe_Attack2` | 1.67 s | **1.34** | Passes, sped up, under the 2.50 ceiling |
| Shieldbearer | 1.4 s | `Primary_Melee_C_slow` | 1.13 s | 1.00 | Passes as authored |
| Gunner | 1.5 s | `SpreadShot` | 1.23 s | 1.00 | Passes as authored |
| Angler | 1.5 s | `Bolt` | 1.10 s | 1.00 | Passes as authored; our own clip |
| Centurion | 1.6 s | `PrimaryAttack_A_Slow` | 1.20 s | 1.00 | Passes as authored |
| Pallbearer | 1.8 s | `AS_BarrowGuard_Strikes` | 1.00 s | 1.00 | Passes as made; the clip of the player's own Barrow Guard, until his own body is made; no floor holds him before |
| Gorge | 2.0 s | `Slap_Left` | 1.30 s | 1.00 | Passes at the agreed length; its body and this clip are not in the game, and no floor holds it before |
| Abyssal Warden | 2.4 s | `PrimaryAttack_LA` | 1.13 s | 1.00 | Passes as authored |
| Walking Grave | 2.4 s | `AS_BarrowGuard_Strikes` | 1.00 s | 1.00 | Passes as made; for both of its attacks; the clip of the player's own Barrow Guard, until its own body is made; no floor holds it before |
| Splinterer | 2.5 s | `Bolt` | 1.10 s | 1.00 | Passes as made; the Angler's clip, until its own body is made; no floor holds it before |
| Gatekeeper | 3.0 s | `Swing1_Medium` | 1.13 s | 1.00 | Passes as authored |
| Nailer | 6.5 s | `AS_SkeletalMage_Throws` | 1.20 s | 1.00 | Passes as made; played once for each of three nails; the clip of the player's own Skeletal Mage, until his own body is made; no floor holds him before |

**None of the seven Demonic enemies needs any compression** since the Corrupted Sentinel has movements of its own
(2026-12-23): its bolt runs for one second and leaves the barrel half a second in, as its wind-up ends. The art pack's clip
it played until then was 2.40 seconds long and ran at 2.40 (1.20 until issue #2808 made its interval one second), and when
the shot left the barrel in it was never measured, which was issue #478. Death's Wraith needs 1.34: its two scythe swings,
`Scythe_Attack2` and `Scythe_Attack5`, are 1.67 seconds each against a 1.25 second interval. For comparison the Brute
plays its walk at 1.11, its chase at 0.94 and its rip-and-throw montage at 1.00
(1.67 until issue #416 made that attack's wind-up as long as its animation).

**The clip the Brute actually plays is not the shortest one, and it is longer
than this table's figure.** The column above records the shortest usable attack
for each enemy, which is what decides whether the interval is achievable at all.
`ACataclysmBruteCharacter::AttackAnimationPath` names
`Attack_Biped_Melee_A`, measured at **1.0000 seconds** in the editor on
2026-08-09. Nothing rate-scales it: `PlayAttackAnimation` passes no window, so it
runs at its authored speed. Against the 1.2 second interval that leaves a fifth
of a second between one swing ending and the next starting, and it is the reason
the interval must not go below 1.0.

## When each ordinary attack actually strikes

Measured 2026-08-21 by `tools/measure_attack_impact.py` for issue
[#526](https://github.com/sdubois777/Cataclysm/issues/526), which replaces the
paragraph that used to sit here saying these had never been measured.

**NOT ONE OF THE THIRTEEN CLIPS CARRIES AN ANIMATION NOTIFY.** Issue #526 asked
for the authored notify where there was one and inspection where there was not.
`tools/probe_attack_impact_sources.py` read every clip through
`unreal.AnimationLibrary.get_animation_notify_events` and every one came back
empty, each with a single empty notify track named `1`. The Paragon packs were
authored for a different game and carry no damage markers, **so every figure
below is from inspection and none is from a notify.**

`clip.get_editor_property("notifies")` does not work at all:
`UAnimSequenceBase::Notifies` is protected and Python refuses it for every clip.
`unreal.AnimationLibrary` is the route that works.

**THREE RULES, AND THEIR AGREEMENT IS THE EVIDENCE.** Choosing one definition of
"the moment it strikes" and trusting it is how the stride measurement came to
report 0.0 cm/s for three walking clips — it followed one bone that looked right
and was never driven, which is issue
[#778](https://github.com/sdubois777/Cataclysm/issues/778). So three independent
answers are computed for each clip: the sample where the striking bone moves
fastest, the sample where it is furthest from the pelvis, and the sample where it
is nearest the ground. Where they agree the answer is solid; where they do not,
the clip is left unmeasured rather than guessed at.

### The control, and one creature fails it

**AGREEMENT BETWEEN THE THREE RULES IS NOT ENOUGH ON ITS OWN.** Three rules that
all read hand motion will agree with each other on a clip where the hand simply
moves, whether or not anything is being struck. So the same measurement is run
over a clip on the same rig that strikes nothing — an idle — and the attack has
to beat it.

That control is not new. `tools/measure_sentinel_release.py` established on
2026-08-20 that hand and muzzle motion cannot say when the Corrupted Sentinel
fires: two methods were tried and `PlantedIntro`, which fires nothing, read at
least as strongly as `Fire_Planted`.

| Creature | Attack peak speed | Control clip | Control peak speed | Margin |
|---|:-:|---|:-:|:-:|
| Brute | 4717 cm/s | `Idle` | 4 cm/s | 1179× |
| Gatekeeper | 5973 cm/s | `Idle` | 20 cm/s | 299× |
| Imp | 2766–4238 cm/s | `NonCombat_Idle` | 36 cm/s | 77× |
| Abyssal Warden | 4466–4837 cm/s | `Idle` | 89 cm/s | 50× |
| Succubus | 4914 cm/s | `Idle_Relaxed` | 201 cm/s | 24× |
| Hellhound | 264 cm/s | `IggyScorch_Idle` | 72 cm/s | **3.7×, too close to trust** |
| **Corrupted Sentinel** | **526 cm/s** | `PlantedIntro` | **674 cm/s** | **FAILS: the clip that fires nothing moves faster** |

**The Corrupted Sentinel cannot be measured this way and no figure for it is
recorded below.** Its art pack's body was planted, so its hands barely moved, and the intro clip
that rooted it moved them more than the firing clip did. That was the third method
to fail on that body; issue
[#478](https://github.com/sdubois777/Cataclysm/issues/478) carries the other two. **It is no longer worn**: since
2026-12-23 the Sentinel's own movements state when each shot leaves the barrel, and the two rows below are the pack's.

### The measurements

| Creature | Clip | Strikes at | Method |
|---|---|:-:|---|
| Brute | `Attack_Biped_Melee_A` | **0.331 s** | inspection; peak speed and lowest point agree, control beaten 1179× |
| Imp | `Attack_A_SetA` | **0.242 s** | inspection; peak speed and furthest reach agree |
| Imp | `Attack_B_SetA` | **not measured** | the three rules disagree by 0.167 s |
| Imp | `Attack_C_SetA` | **not measured** | the three rules disagree by 0.330 s |
| Imp | `Attack_D_SetA` | **0.278 s** | inspection; peak speed and furthest reach agree |
| Imp | `Attack_E_SetA` | **0.308 s** | inspection; peak speed and furthest reach agree |
| Hellhound | `Scorch_Primary_Fire_Med` | **not measured** | the three rules disagree by 0.338 s, and it beats its control only 3.7× |
| Abyssal Warden | `PrimaryAttack_LA_Fast` | **0.176 s** | inspection; peak speed and furthest reach agree |
| Abyssal Warden | `PrimaryAttack_RA_Fast` | **0.168 s** | inspection; peak speed and furthest reach agree |
| Corrupted Sentinel | `Fire_Planted` | **not measured** | the three rules disagree by 1.040 s |
| Corrupted Sentinel | `Fire_Planted_B` | **not measured** | the rules agreed, **but the creature fails its control** and the agreement is worthless |
| Succubus | `Primary_Attack_Normal` | **0.156 s** | inspection; peak speed and furthest reach agree, `hand_l` peaks at the same moment, control beaten 24× |
| Gatekeeper | `Swing1_Medium` | **0.282 s** | inspection; **all three rules agree within 0.057 s**, control beaten 299× |

Eight of the thirteen are measured. **Five are not, and a number was not invented
for them.**

**`Fire_Planted_B` WAS PUBLISHED AS 1.755 s AND THAT WAS WITHDRAWN THE SAME DAY.**
Its three rules agreed, which is why it was published; the control was added
afterwards and the creature fails it, so the agreement was two rules agreeing
about ordinary movement rather than about a shot. It is recorded here because a
withdrawn figure that leaves no trace gets published again.

### What that means in play

**All five are fixed, by two different routes.**

| Creature | Play rate | Strike in play | Damage lands at | Gap |
|---|:-:|:-:|:-:|---|
| Gatekeeper | 1.00, after waiting 0.689 s | 0.971 s | 0.971 s, the wind-up's end | **none** |
| Succubus | 1.00, after waiting 0.344 s | 0.500 s | 0.500 s, the quick cast's end (1.300 s until issue #2808) | **none** |
| Brute | 1.00 | 0.331 s | 0.331 s, the damage waits for the swing | **none** |
| Imp | 1.00 | 0.242 to 0.308 s | the drawn swipe's own strike; 0.276 s for B and C | **none** for A, D and E; B and C are not measured |
| Abyssal Warden | 1.00 | 0.168 to 0.176 s | 0.176 s, the left swing | **none**, at the left swing |

**The two that are fixed wait rather than speed up.** Their clips reach the blow
sooner than the damage arrives, so the clip is started later instead of being
stretched — stretching one to fill a window was tried on the Brute and reported
from a play session as slow motion. The creature stands in its ordinary idle,
which moves, and then performs the whole attack as one movement.

`ACataclysmEnemyCharacter::StrikeAlignedPlayRate` and `StrikeAlignedDelaySeconds`
are the shared rule. The Brute has used it for its two abilities since
2026-08-08 and it moved to the base on 2026-08-21 so these two could use it
rather than a second copy of it. Issue
[#784](https://github.com/sdubois777/Cataclysm/issues/784).

**The other three had a different cause and are fixed the other way round.**
Their ordinary attack is not telegraphed at all, so there is no window to start a
clip inside: `AttackTarget` applied the damage and then started the clip, so the
hit always landed before the blow. Since issue
[#783](https://github.com/sdubois777/Cataclysm/issues/783) the clip starts when
the attack is ordered and the DAMAGE waits, for the clip's strike divided by the
rate it is played at. `ACataclysmEnemyCharacter::StrikeWhenTheSwingConnects` and
`LandPendingBasicAttack` are the shared rule. A creature that dies, is stunned or
knocked down, or is frightened in the gap does not land the blow, and a target
that walked out of reach in the gap is missed, as walking out of the Gatekeeper's
sweep is -- unless a rule ordered the strike (Echoes of the Past, the Staff's
Compel), which lands wherever the target stands, as it always did.
`docs/DECISIONS.md` has the rulings.

**The Imp's two unmeasured swipes land at the mean of its three measured ones**,
0.276 s, which is a judgement and not a measurement: the three measured swipes
connect within 0.066 s of one another.

**The Hellhound's bite lands 0.30 s in**, where the teeth of its own movements meet, since 2026-12-24. Until then it landed
at once, because the moment could not be measured on the art pack's clip; the row above is that clip's.

**Re-run the measurement after importing or replacing any of these:**

```
python tools/run_editor_python.py tools/probe_attack_impact_sources.py
python tools/run_editor_python.py tools/measure_attack_impact.py
```

Both change nothing. The results land in
`game/Saved/Logs/run_editor_python.log`, on lines beginning `PROBE|` and
`IMPACT|`. **Read the control section at the end of the second one before using
any figure from it.**

### War's measured strikes

**Measured on 2026-12-10 for slices 1a and 1b of the War creatures plan**, by `tools/measure_attack_impact.py`'s three
rules run on War's clips in the editor (a copy of the script that names War's clips; the original names the seven
Demonic enemies'). Every clip below beat its creature's idle control by a wide margin: Terra's idle peaks at 29 cm/s
against swings of 2,423 to 2,865 cm/s, Feng Mao's at 13 cm/s against cuts of 10,792 to 18,698 cm/s.
`tools/tests/test_war_creatures_match_the_model.py` holds each figure here to its C++ constant.

| Creature | Clip | Strikes at | Method |
|---|---|:-:|---|
| Shieldbearer | `Primary_Melee_A_slow` | 0.509 s | peak speed and furthest reach agree |
| Shieldbearer | `Primary_Melee_B_slow` | 0.381 s | peak speed and furthest reach agree |
| Shieldbearer | `Primary_Melee_C_slow` | 0.394 s | peak speed and furthest reach agree |
| Shieldbearer | `Primary_Melee_D_slow` | **not measured** | the three rules disagree by 0.178 s. **Not played**: dropped from the swings on 2026-12-10 rather than judged by eye |
| Shieldbearer | `Q_swing_B` (the Wide Swing) | 0.355 s | peak speed and furthest reach agree. It replaced 1.55 s, half the clip, slice 1a's placeholder |
| Archer | `Primary_Fire_Fast` | **not measured** | the three rules disagree by 0.195 s. Read from the file on 2026-12-21: the clip begins with the bow drawn, its string is let go within the first 0.033 s, and it is drawn again from 0.267 to 0.40 s. So it is begun at 0.267 s and the arrow leaves as it reaches its end, 0.333 s later; then it goes on from its beginning. Until 2026-12-23 the arrow left at 0.3 s |
| Legionary | `Melee_A_Fast` | 0.126 s | peak speed and furthest reach agree |
| Legionary | `Melee_B_Fast` | 0.271 s | peak speed and furthest reach agree |
| Legionary | `Melee_C_Fast` | 0.120 s | peak speed and furthest reach agree |
| Legionary | `Dash_Attack` (the Lunge) | 0.242 s | peak speed and furthest reach agree. It replaced 0.5 s, about half the clip, slice 1a's placeholder |

**Five more, read on 2026-12-21 from the pack's files, with no editor.** A script that is not in the repository reads a
clip's stored positions and turns, puts the skeleton together and applies the same three rules. Its control is six
clips the editor had measured: the Shieldbearer's `Q_swing_B`, `Primary_Melee_A_slow` and `Primary_Melee_B_slow` came out
within 0.001 s of the table above, and three of the Brute's put its hands where the editor had. Against each creature's
`Idle`: the Gunner's gun and hands move less than 5 cm in it, the Centurion's sword peaks at 7 cm/s, and the Diver's wings,
which sway as it stands, peak at 26 cm/s against 8,677 in the wing beat.

| Creature | Clip | Strikes at | Method |
|---|---|:-:|---|
| Gunner | `TheEleven` | 0.800 s | the rules do not agree, so read from the kick: the gun stands still from 0.3 s until 0.800 s and is 34 cm farther back at 0.833 s. It replaced 1.717 s, half the clip |
| Gunner | `SpreadShot` | 0.167 s | the rules do not agree, so read from the kick: the shotgun is level at 0.167 s and is thrown up after it. It replaced 0.617 s, half the clip |
| Diver | `E_Ability_Wing_Flap` | 0.278 s | the wings' peak speed (0.282 s) and lowest point (0.274 s) agree. It replaced 0.967 s, half the clip |
| Centurion | `Ability_Q_Throw` | 0.443 s | the sword's peak speed (2,628 cm/s) and furthest reach agree. It replaced 1.25 s, half the clip |
| Centurion | `Ability_Q_Catch` | 0.333 s | the frame the sword is back in the hand, 10 cm from it; one frame before it was 1.5 m away. It replaced 0.583 s, half the clip |

**Six swings more, read on 2026-12-23 in the same way.** The moment used is when the blade is fastest. The rules do not all
agree: the blade is furthest out 0.08 s later in the Diver's first cut, and 0.07 to 0.17 s later in three of the Centurion's
four. Until then each blow landed as its swing began.

| Creature | Clip | Strikes at | Method |
|---|---|:-:|---|
| Diver | `Primary_Attack_A_Fast` | 0.391 s | the weapon's peak speed |
| Diver | `Primary_Attack_B_Fast` | 0.321 s | the weapon's peak speed |
| Centurion | `PrimaryAttack_A_Slow` | 0.215 s | the weapon's peak speed |
| Centurion | `PrimaryAttack_B_Slow` | 0.195 s | the weapon's peak speed |
| Centurion | `PrimaryAttack_C_Slow` | 0.174 s | the weapon's peak speed |
| Centurion | `PrimaryAttack_D_Slow` | 0.189 s | the weapon's peak speed |

**The Gunner's swings are not measured yet**, and land at once.

### The Rift Duelist's measured strikes

**Measured on 2026-12-21 from the pack's files, with no editor** (its section below says how), by the same three rules.
The control is its standing clip `Iddle1`, whose hands peak at 108 cm/s.
`tools/tests/test_the_rift_duelist_matches_the_model.py` holds each figure here to its C++ constant.

| Creature | Clip | Strikes at | Method |
|---|---|:-:|---|
| Rift Duelist | `Anim_Attack1_Alien5Remake` | 0.568 s | the right hand, 2,057 cm/s; peak speed and furthest reach agree |
| Rift Duelist | `Anim_Attack2_Alien5Remake` | 0.318 s | the left hand, 1,949 cm/s; peak speed and furthest reach agree |
| Rift Duelist | `Anim_Attack3_Alien5Remake` | 0.394 s | the left hand, 2,415 cm/s; peak speed and furthest reach agree, as the clip ends |
| Rift Duelist | `Anim_Kick_Alien5Remake` | 0.202 s | the left foot, 2,471 cm/s; all three rules agree within 0.036 s |

**In `Attack1` the left hand moves faster than the right, 2,900 cm/s**, but away from its furthest reach, which it has at
the clip's start: that sword is drawn back while the right one cuts. Read from drawings of the skeleton through the clip,
and not yet seen in the game.

## How fast the locomotion animations were authored to move

A walking animation is authored for a character travelling at some speed. Play it
on a character that moves at a different speed and the planted foot slides. That
speed is not stored in the asset — none of these have root motion.

**The figure in use is set by eye, and that is deliberate.** The criterion is
whether a planted foot appears to slide, which is a judgement about what a person
sees. `tools/measure_animation_stride.py` produces an estimate to start from: it
samples the `ik_foot_l` and `ik_foot_r` bones every frame, takes whichever is
lower as the planted one, and averages how fast that foot travels backwards over
the gait cycle.

Measured and set 2026-08-07:

| Animation | Script estimate | In use | Note |
|---|:-:|:-:|---|
| `Idle_Biped` | 0.0 cm/s | — | The control. Standing still must read zero, and does. |
| `Jog_Biped_Fwd` | 242.9 cm/s | **225 cm/s** | What the Brute plays. Set by eye; the estimate agrees to 8%. |
| `Jog_Quad_Fwd` | 304.5 cm/s | **350 cm/s** | What the Brute plays while chasing. The all-fours stance. Set by eye; the estimate reads 15% low against it. |
| `Run_Fwd` | not measurable | — | Reads 0 on every axis: it does not key the IK foot bones, so the method cannot see it. |

The Brute moves at its designed 250 cm/s, so it plays `Jog_Biped_Fwd` at
250 ÷ 225 = **1.11**.

### Two gaits, chosen by what the brain is doing

The Brute plays `Jog_Biped_Fwd` while wandering and `Jog_Quad_Fwd` while chasing,
selected by brain state rather than by speed. It has to be by state: its movement
speed is the same designed 250 cm/s either way, so speed cannot tell the two
apart.

`Jog_Quad_Fwd` is the all-fours stance, and that is the point of choosing it: it
reads as having noticed the player through posture as well as pace.

**The Brute does speed up while chasing**, from 250 to 330 cm/s, which is a
designed figure in `sim/cataclysm_sim/enemy_stats.py` rather than an animation
one. So the chase animation plays at 330 ÷ 350 = **0.94**. It chased at 500 until
issue #417, 2026-12-23.

The 350 was set by eye on 2026-08-07. The measuring script says 304.5, and it
also said 242.9 for the walking animation where the by-eye answer was 225 — it
reads high on the walk and low here, which is within the roughly ten percent the
script's own documentation claims for itself.

**Two candidates were rejected, both measured on 2026-08-07.**

`Sprint_Biped_Fwd` returns bone poses identical to `Jog_Biped_Fwd` at every time
sampled, with the same 1.000 s length, the same 29 frames and the same 189
tracks. The pack realises a sprint by playing the jog faster rather than by
animating a second gait. `Sprint_Quad_Fwd` duplicates `Jog_Quad_Fwd` the same
way. Issue #386.

**Corroborated a second way on 2026-08-08**, because the first measurement can no
longer be repeated: it used
`unreal.AnimationBlueprintLibrary.get_bone_pose_for_frame`, and that class is not
exposed in this engine build — `tools/probe_brute_animation.py` reports it absent.
The independent check is file size. `Jog_Biped_Fwd.uasset` is 176,346 bytes and
`Sprint_Biped_Fwd.uasset` is 176,317, a difference of 29 bytes in 176 KB;
`Jog_Quad_Fwd.uasset` and `Sprint_Quad_Fwd.uasset` are 160,766 and 160,778, twelve
bytes apart. A difference that small is the asset name and its identifiers, not
different bone data.

**Measured directly on 2026-08-08 and confirmed.** `tools/compare_animation_clips.py`
evaluates both clips with `unreal.AnimPoseExtensions`, which this engine build
does expose, and compares the pelvis and both feet at 25 points through each clip.
That is a different method from the original one and from the file-size check.

| Pair | Largest difference on any bone at any sample | Verdict |
|---|--:|---|
| `Jog_Biped_Fwd` / `Sprint_Biped_Fwd` | 0.0000 cm | the same animation |
| `Jog_Biped_Bwd` / `Sprint_Biped_Bwd` | 0.0000 cm | the same animation |
| `Jog_Biped_Lft` / `Sprint_Biped_Lft` | 0.0000 cm | the same animation |
| `Jog_Biped_Rt` / `Sprint_Biped_Rt` | 0.0000 cm | the same animation |
| `Jog_Quad_Fwd` / `Sprint_Quad_Fwd` | 0.0000 cm | the same animation |
| `Jog_Quad_Bwd` / `Sprint_Quad_Bwd` | 2.3169 cm | **not identical** |
| `Jog_Quad_Lft` / `Sprint_Quad_Lft` | 1.2927 cm | **not identical** |
| `Jog_Quad_Rt` / `Sprint_Quad_Rt` | 1.8512 cm | **not identical** |
| `Jog_Biped_Fwd` / `Jog_Quad_Fwd` (control) | 149.4755 cm | different animations |

**The control is what makes the zeros mean anything.** Comparing the biped jog
against the quadruped jog gives 149 cm, so the method resolves clips apart rather
than returning the same thing for everything.

**Three quadruped pairs are not identical, and that is new.** They differ by one
to two centimetres at a foot, over a clip 0.53 seconds long. That is far too small
to be a different gait — a stride carries a foot through more than a metre — but it
is not zero, so the flat statement that every `Sprint_*` clip duplicates its jog
is not quite true. It holds exactly for all four biped directions and for the
quadruped forward clip, which are the ones that matter, because forward is the
only direction either gait is used in.

The by-eye check in the editor is no longer needed for the forward clips. Nothing
turns on the three sideways and backward quadruped pairs.

**What it means for the animation Blueprint, issue #387.** A locomotion blend
space cannot have a walk axis and a run axis, because there is only one gait per
stance. The two real choices the pack offers are the biped jog and the quadruped
jog, which is what the current C++ already selects between by brain state.

`Run_Fwd` is genuinely distinct — 0.667 s, 20 frames, 47 tracks against 189 —
but it carries no `ik_foot_l` track, which is the measured reason the script
reads zero for it. Its play rate would be a guess, and it looked like running on
the spot.

Both chase figures can be retuned live: `Cataclysm.Brute.ChaseAnimation` takes an
asset path and `Cataclysm.Brute.AuthoredChaseSpeed` takes the speed that clip was
authored for.

To change it without a rebuild, use the console variable
`Cataclysm.Brute.AuthoredWalkSpeed` during a play session. Zero returns to the
value above.

### Two earlier values were wrong, and how is worth keeping

**500 cm/s** was an outright guess. It made the play rate 0.50, so the animation
ran at half speed while the body moved at full speed, and the planted foot slid
forwards while the other leg swung.

**373.7 cm/s** came from the measuring script when it averaged only the top
quartile of its samples, on the reasoning that those were the frames where a foot
was genuinely planted. That measures the peak of the foot's velocity curve rather
than a representative speed, and was 66% high. The project owner tuning by eye
found 225, which is what exposed it. The script now averages the whole cycle and
skips the frame where the tracked foot swaps, which brought it to 242.9.

**The IK foot bones never touch the ground** — on Rampage they stay 20 cm or more
above it — so "the lower foot" is an approximation of "the planted foot". Treat
the script's output as a starting estimate good to roughly ten percent, not an
answer.

**Forward is −Y in these animations**, which is why the Brute's mesh component
carries a −90 degree yaw to face the way its actor faces. A first version of the
measurement assumed forward was X and reported a nonsense 38 cm/s jog; the
symptom was a negative median with symmetric extremes, which is what measuring a
side-to-side axis looks like.

The same script and reasoning apply to the other six enemies when their
locomotion is built.

## How far a step carries: measured from pictures, 2026-12-24

Common creatures crossed the picture at their own speed under a camera that stood still (the scenes `steps_*` of `tools/body_shots.py`), with their
walking clip at the rate it was made for. A foot that stands should not move over the floor; what it does move is the slide, and **a clip carries the walking
speed less the slide**. A pixel is 0.54 to 0.66 cm there. No clip was opened.

| Creature | Walks at | Its standing foot slides | The clip carries | Since then |
|---|:-:|:-:|:-:|---|
| Legionary | 500 | 90 forwards; one foot 35, the other 105 | 410 | plays at 1.22 |
| Gunner | 300 | 75 backwards | 375 | plays at 0.80 |
| Lich | 300 | about 100 forwards | about 200 | plays at 1.5 |
| Grave Risen, in his body | 400 | about 190 forwards | about 200 | plays at 2.0 |
| Shieldbearer | 460 | 20 to 30 forwards | 435 | as made |
| Archer | 400 | 10 to 15 forwards | 385 | as made |
| Diver | 500 | 10 forwards | 490 | as made |
| Warlord | 300 | 20 backwards on one foot, 20 forwards on the other | 300 | as made |
| Brute | 250 | 20 forwards | 230; 225 was set by eye, above | by its animation Blueprint |
| Corrupted Stalker | about 600 | none that is seen | as it walks | by its animation Blueprint |
| Corrupted Sentinel | 250 | 5 to 18 forwards | made for 250 | the check of this way of measuring |

All in cm a second, at the size of a Common one. **Not measured: the Gatekeeper and the Centurion**, whose robe and coat hide their feet, and the Champion.

## Per-enemy animation inventory

Durations in seconds. Only attack-relevant animations are listed; each character
also has locomotion, hit reactions, deaths and stuns.

### The Imp — ten bodies of our own

Since 2026-12-23. Made in Blender by `tools/models/imp_models.py` and brought in by `tools/models/imp_import.py`:
`Models/Imp/SK_Imp_1` to `SK_Imp_10`, 1.04 to 1.12 m high, all on one skeleton of 31 joints, with one of three tones of
skin. Each imp wears the next. One arm is too heavy for the body, the left one in 1, 4, 5, 8 and 9, and every movement is
there for either arm, as `Imp_<movement>_HeavyL` and `_HeavyR` under `Models/Imp/Clips`. Lengths in seconds:

| Movement | Length | Note |
|---|:-:|---|
| `Run` | 0.42 | Made for 650 cm/s, so it plays at 1 |
| `Trot` | 0.46 | The player's own imp, upright, at 440 cm/s |
| `Swipe_1`, `_2`, `_3` | 0.80 each | Light hand, heavy hand, both; the blows fall at 0.242, 0.276 and 0.308 s |
| `Climb` | 0.90 | The player's own imp comes out of the ground |
| `Struck_Front`, `_Back`, `_Left`, `_Right` | 0.33 each | Whole poses, not additive |
| `Wait`, `Afraid`, `Stun`, `Stunned`, `Fall`, `Down`, `GetUp` | 2.60, 0.42, 0.25, 1.40, 0.35, 1.20, 0.45 | |
| `Death_BurntOut`, `_Thrown`, `_Crawls` | 1.20, 1.00, 1.60 | Its coals go out over that time |

**The moments its swipes connect are older than these movements** and stayed: they were measured on the art pack's, below,
and the movements were made for them. So did the capsule, 60 cm across and 175.9 cm high.

### The melee lane minion, which the Imp wore until 2026-12-23

**The Voidling plays these clips in the pack's body.** What follows was measured for the Imp.

Under `ParagonMinions/Characters/Minions/Down_Minions/Animations/Melee/`.

**Measured 2026-08-20** with `tools/probe_imp_animation.py` and
`tools/measure_animation_stride.py`, when the creature was built. Every length
recorded here on 2026-08-07 was read again and matched; everything else in this
section is new.

| Animation | Length | Note |
|---|:-:|---|
| `Attack_A_SetA` .. `Attack_E_SetA` | 0.80 each | **The five the creature uses.** All fit the 0.9 s interval as authored |
| `Attack_A_SetB` .. `Attack_E_SetB` | 0.83 each | Also fit. Unused, so that all five drawn clips are the same length |
| `Attack_A` .. `Attack_D` | 1.00 each | Longer than the interval. **Not usable** for the basic attack |
| `NonCombat_Idle` | 10.17 | Standing. **The only idle in the folder** — there is no combat idle to prefer |
| `NonCombat_JogFwd_B` | 1.50 | **The walk the creature wears.** See the speeds below |
| `NonCombat_JogFwd`, `_A` | 2.03 each | |
| `Combat_JogFwd`, `_AggroMinion` | 1.80 each | |
| `Combat_JogFwd_Start` | 0.37 | Leads into the combat walk |
| `Death_A` | 2.13 | |
| `Death_B` | 0.50 | |
| `Death_C` | 0.60 | |
| `Death_D` | 0.51 | |
| `Death_E` | 0.64 | |
| `HitReact_Front`, `_Back`, `_Left`, `_Right` | 0.67 each | Nothing plays these yet |
| `Stun` | 3.67 | |
| `KnockUp`, `KnockUp_A` | 2.00 each | |

**Five deaths, which is more than any other creature in the project has.** The
Brute ships one, the Abyssal Warden and the Hellhound two.
`ACataclysmEnemyCharacter::PlayDeathAnimation` draws one of however many it is
given, and this is the creature that dies ten at a time. All five are inside
`UCataclysmEnemyDeath::LongestCorpseSeconds`, which is 4.0.

#### The walk, and why it wears a clip named for not being in combat

Authored ground speeds, measured from the planted foot:

| Animation | Authored speed | Play rate for 650 cm/s | Verdict |
|---|:-:|:-:|---|
| `NonCombat_JogFwd_B` | **382.6 cm/s** | **1.699** | Used |
| `NonCombat_JogFwd`, `_A` | 277.9 cm/s | 2.339 | Fits, slower |
| `Combat_JogFwd`, `_AggroMinion` | 241.1 cm/s | 2.696 | **Above the 2.50 ceiling** |
| `NonCombat_Idle` | 0.0 cm/s | — | The control |

So the combat walk cannot be worn by a creature designed to move at 6.5 metres
per second, and the fastest clip in the pack is one of the non-combat variants.

**This rig is the one that found the stride measurement was lying.**
`Minion_Lane_Core_Skeleton` animates 69 bones and **not one of them is an `ik_`
bone**, and `tools/measure_animation_stride.py` read the planted foot through
Epic's `ik_foot_l` and `ik_foot_r`. A bone the skeleton does not have returns an
identity transform rather than raising, so both walks and the idle all measured
0.0 cm/s and the walks looked like idles. The tool now picks the rig from the
bones a clip really drives — this one is tracked through `foot_l` and `foot_r` up
the leg — and refuses out loud when it recognises none.

#### How wide it actually is

The reference-pose bounds say 174.2 cm across, and that is an arm span. Measured
from the skeleton instead:

| Measurement | Value |
|---|:-:|
| Shoulder to shoulder | **63.5 cm** |
| Hip to hip | 16.7 cm |
| Mesh height | 175.9 cm |

**The mesh at its authored size already is the width the design specifies.** The
Imp's designed body radius is 0.30 m, so the creature is 60 cm across, and the
shoulders are 63.5. That is why `ACataclysmImpCharacter::ImpMeshScale` is 1 and
why the note above — that a small swarming creature means scaling this mesh down
— was not followed: scaling it down would make the body narrower than its own
collision, and it could not be paid for anyway, because a smaller mesh takes a
shorter stride and needs a higher play rate. At 90 cm tall the walk would need
3.32 against a ceiling of 2.50. Issue
[#760](https://github.com/sdubois777/Cataclysm/issues/760) is whether the
resulting person-sized imp reads as a swarm.

The mesh has **one material slot**, `M00_Dawn_Melee`, so there is nothing on it
to hide or recolour by section.

### The Corrupted Sentinel — our own

A low four-legged beast in the skin of the imps, whose tail is a siege gun of iron carried over its back. Made with Blender by
`tools/models/sentinel_models.py`, `sentinel_skin.py` and `sentinel_clips.py` and brought in by `sentinel_import.py`, all under
`Models/Sentinel/`: `SK_Sentinel` and, in `Clips/`, seventeen movements. Until 2026-12-23 it wore the art pack's siege lane
minion, `Minion_Lane_Siege_Dawn`; what was measured of that is in this file's history before that day.

| Movement | Length | Note |
|---|:-:|---|
| `Sentinel_Wait` | 4.00 | Standing, a loop |
| `Sentinel_Walk` | 0.76 | A loop, made for its 250 cm/s |
| `Sentinel_Afraid` | 0.60 | A loop, while it flees |
| `Sentinel_Bolt` | 1.00 | The bolt leaves the barrel at 0.50 |
| `Sentinel_Mortar` | 2.30 | The shell leaves the barrel at 1.2571 |
| `Sentinel_Struck_Front`, `_Back`, `_Left`, `_Right` | 0.40 | |
| `Sentinel_Stun`, `Sentinel_Stunned` | 0.45, 1.80 | Going down once; the second is a loop |
| `Sentinel_Fall`, `Sentinel_Down`, `Sentinel_GetUp` | 0.60, 1.60, 0.90 | Knocked down; the middle one is a loop |
| `Sentinel_Death_Slumps`, `_Backfires`, `_Topples` | 1.70, 1.60, 1.50 | One of the three, drawn as it dies |

**Both shots are seen to leave the bone `Muzzle`**, 2.25 m up as it stands and 3.4 m as the shell leaves, and draw in to their
own line within the first metres. Where a shot begins to fly and to strike is the middle of the creature, as before.

**It stands 40 cm back in its capsule**, which is 70 cm in radius, half the width over its paws, and lies under its chest and
forelegs: the head is then 55 cm out in front of it at most and the tail 160 cm behind. The capsule's half height is the 98.1 cm
it had.

Its two materials hold four numbers the game tells them: `Warning` and `WarningLeft`, the light in its cracks while the mortar
loads and after the shell has left, and `FallsAt` and `BurnsOutIn`, when its glow begins to go out as it dies and how long that
takes.

### The Brute — Rampage

| Animation | Length | Note |
|---|:-:|---|
| `Attack_Melee_A`, `_B`, `_C` | 0.97 | Basic attacks |
| `Attack_Biped_Melee_A`, `_B`, `_C` | 1.00 | Upright variants |
| `Ability_GroundSmash_Start` | 0.83 | Stomp wind-up |
| `Ability_GroundSmash_Loop` | 0.03 | Holds the wind-up open |
| `Ability_GroundSmash_End` | 0.70 | Stomp release |
| `Ability_RMB_Smash` | 1.17 | Heavier single smash |
| `Ability_Enrage_Start` / `_End` | 1.27 each | |
| `Idle_Biped` | 4.33 | Standing |
| `Jog_Biped_Fwd` | 1.00 | The walk |
| `Sprint_Biped_Fwd` | 1.00 | Not a second gait. Measured identical to the jog to 0.0000 cm; see below |
| `Jog_Quad_Fwd` | 0.53 | The chase, on all fours |
| `Death_A` | 0.7667 | Dying. **The only death clip the pack ships**, so this creature always falls the same way. Measured 2026-08-19 for issue #522 |
| `Sprint_Quad_Fwd` | 0.53 | Not a second gait either. Measured identical to 0.0000 cm; see below |

**Rip and Toss**, the thrown rock. Measured 2026-08-08 and never recorded here
before: issue #382 listed these figures and stated in terms that they had not
been re-measured. They are now, and every one matches what #382 quoted.

| Animation | Length | Note |
|---|:-:|---|
| `Ability_RipNToss_Rip` | 1.13 | Tears the rock out of the ground |
| `Ability_RipNToss_Idle` | 7.67 | Standing while holding it |
| `Ability_RipNToss_Toss` | 0.87 | The throw. The throwing hand reaches the top of its arc, which is where the rock is released, at **0.539 s** |
| `Ability_RipNToss_Toss_Enraged` | 0.87 | A second throw clip. Its throwing hand reaches the top of its arc at **0.539 s** as well |
| `Ability_RipNToss_Cancel` | 0.47 | Drops it without throwing |

**The enraged throw releases at exactly the same moment as the ordinary one.**
Measured 2026-08-08 with `tools/measure_animation_impact.py`, which now covers
both. Issue #416 lists switching to this clip as one of four ways to stop the
throw montage being compressed; this measurement rules that one out. The two
clips are not identical -- the left hand does something different, reaching 4 cm
at 0.173 s against the ordinary clip's 40 cm at 0.067 s -- but the right hand,
which is the one holding the rock, follows the same arc to the same peak at the
same time.

**The throw montage plays as it was made.** The rock does not leave the hand until
1.133 + 0.539 = **1.672 s** into the montage, and
`ACataclysmBruteCharacter::RockThrowWindUpSeconds` is **1.67 s** since issue #416,
so `MontageRateFor` gives it a play rate of **1.00**. Until 2026-12-21 the wind-up
was 1.000 s and the whole rip and throw ran at 1.672 times its speed. The project
owner judged that by playing it on 2026-08-09: "oh, his arms do move too fast. It
looks like he's throwing the rock super fast but then it comes out much slower
than expected."

The pack also ships the rock itself and the mess it makes. One of the four rows
below is in use.

| Asset | Folder under `game/Content/ParagonRampage/` | State |
|---|---|---|
| `SM_Rock_To_Hold` | `Characters/Heroes/Rampage/Meshes/Rocks/` | **In use.** The throw flies it. `ACataclysmBruteCharacter::RockMeshPath` names it and hands it to `ACataclysmProjectile::Fire`. Issue #404 |
| `M_Rock_To_Throw` | `Characters/Heroes/Rampage/Materials/Rocks/` | Not drawn since issue #2975. Four of its texture nodes name no texture, so it does not compile for a packaged game, which drew the rock and the hole in the engine's default material. The Brute paints `/Game/Effects/M_WarlordStone`, the project's own stone, on both |
| `SM_Rampage_Rock_Rip_Crater` | `FX/Meshes/Debris/` | Not used. The hole left where the rock was torn out. Issue #421, with the carry state |
| `SM_Rampage_Rock_FragA` to `FragE` | `FX/Meshes/Debris/` | **In use.** The thrown rock breaks into them where it stops. Issue #422 |

**Where the rock goes in the creature's hand, measured 2026-08-08.** The Rampage
mesh has **no sockets at all** -- `find_socket` answers null for every name
tried, including `weapon_r`, `hand_r` and `RockSocket`. So a held prop attaches
to a bone.

**The bone is `hand_r`. It was `weapon_r` until issue #470, and that was wrong.**

`weapon_r` is the rig's prop bone, and through these clips the animator drives it
as **the rock itself** rather than as the hand. It sits at ground level during
`Ability_RipNToss_Rip`, which is the rock being torn out of the floor, and during
`Ability_RipNToss_Toss` it is flung away from the creature along the throw's own
path. Measured by `tools/measure_rock_launch_point.py` on 2026-08-09 it reaches
**1253 cm** from the creature's root. `hand_r` never exceeds **255 cm**.

| Clip | Moment | `hand_r` | `weapon_r` | Apart |
|---|---|---|---|---|
| `Idle_Biped` | start | (-90.5, -17.8, 69.3) | (-92.3, -18.0, 70.1) | 1.8 cm |
| `Ability_RipNToss_Idle` | start | (-88.0, -77.1, 76.6) | (-67.7, -31.0, 40.5) | 60 cm |
| `Ability_RipNToss_Toss` | 0.433 s | (-60.5, 81.4, 209.6) | (-45.2, 190.8, 211.1) | 110 cm |
| `Ability_RipNToss_Toss` | **0.539 s, the release** | (-16, 89, 238) | (27, 668, 455) | **620 cm** |
| `Ability_RipNToss_Toss` | 0.607 s | (-11.8, 96.3, 217.8) | (157.0, 1151.8, 468.6) | 1098 cm |

**The 0.433 second row is what misled this document.** It was the only sample
taken through the toss, it was labelled "half way", and at that moment the two
bones differ by about a metre, which reads as an ordinary prop offset. They keep
separating for another fifth of a second, and
`ACataclysmBruteCharacter::RockThrowStrikeIntoReleaseSeconds` puts the release at
0.539 seconds, after that. Launching from `weapon_r` therefore put the rock
**6.68 metres in front of the creature and 4.55 metres above its feet**, so a
throw at anything nearer than about 6.6 metres travelled BACKWARDS towards its
target. The rock held in the hand hangs off the same bone, so it was flung the
same way and the player watched it go.

Forward is +Y here, so the second number in each triple is the one that matters
and the third is height above the feet.

`hand_r` works for both halves of the animation. It reaches the floor during the
rip -- 2.9 cm above the root at 0.264 seconds -- so the rock still reads as being
torn out of the ground, and it stays with the body through the throw.

The carried rock still needs no offset and no scale: where it sits is authored in
the animation. Issue #421 expected that to be a judgement somebody had to make by
eye, and the measurement removed it.

**The skeleton also carries eleven `rock_spikes_*` bones.** They are body
armour on the creature's arms, not the thrown rock, and nothing uses them.

**The five fragments carry no material, and that is a trap.** Measured
2026-08-08: every one of `SM_Rampage_Rock_FragA` through `FragE` has
`/Engine/EngineMaterials/WorldGridMaterial` assigned, which is the engine's grey
checkerboard placeholder. So does `SM_Rampage_Rock_Rip_Crater`. Spawning any of
them as they come puts large checkered lumps on the floor, which is worse than
nothing appearing at all.

`ACataclysmDebrisBurst::Scatter` therefore takes the material as an argument, and
`ACataclysmBruteCharacter` passes the stone it paints on the rock itself, the
project's own since issue #2975. Two other debris meshes beside them do carry real
materials, which is what shows the placeholder is a property of these particular
assets rather than of the pack:

| Mesh | Material assigned |
|---|---|
| `SM_Rock_To_Hold` | `M_Rock_To_Throw` |
| `SM_Rampage_Rock_FragA` to `FragE` | `WorldGridMaterial` (the engine placeholder) |
| `SM_Rampage_Rock_Rip_Crater` | `WorldGridMaterial` (the engine placeholder) |
| `SM_Rock_02` | `M_RockPile_MeshEmit_01` |
| `SM_Boulders_1` | `M_RockSlab` |

**Where the rock comes out of the ground, measured.** Issue #432 asks where the
crater goes, and the animation answers it. Following both hands through
`Ability_RipNToss_Rip` with `unreal.AnimPoseExtensions` on 2026-08-08:

| Bone | Lowest at | Position in the animation's own space |
|---|---|---|
| `hand_l` | 0.2833 s | (83.8, 62.0, 2.9) |
| `hand_r` | 0.2644 s | (-84.9, 43.7, 2.9) |

Their midpoint is **(-0.6, 52.9)**, so the rock comes out **52.9 cm in front of
the creature**, on the floor. The half-centimetre is the check on the whole
measurement: a two-handed rip is symmetric about the centre line, and a midpoint
anywhere else would have meant the wrong bones or the wrong axis.

**Forward is +Y in that space, not +X.** The Rampage mesh takes a -90 degree yaw
on its component to face the way its actor faces.
`tools/measure_animation_stride.py` records the same trap from the other side: a
first version of it measured X, got symmetric extremes about zero -- the
signature of a side-to-side axis -- and reported a nonsense jog speed.

**The clip is 1.1333 s long**, so the hands reach the ground 23% of the way
through it. The wall-clock moment is that 0.2644 divided by the montage's play
rate, which is 1.00 since issue #416.

**The fragments are also large.** Their half-widths run from 56 to 96 cm against
the whole rock's 103, so five of them at their authored size would be five more
boulders rather than one rock broken up. `Scatter` sizes each piece from its own
bounds to a width the caller asks for, which is why they come out consistent.

The rock is scaled to the projectile's own body width rather than shown at its
authored size, so what is drawn and what the sweep hits are one thing rather than
two numbers that can disagree. That is why it is not boulder-sized in flight.

**The rip clip was longer than the telegraph it played inside** until issue #416:
the wind-up was 1.0 s and the clip is 1.13 s, so at authored speed it was cut off
before the rock came free. `ACataclysmBruteCharacter::PlayOneShot` speeds a clip
up to fit and never slows one down for that reason.

The ground smash splitting into start, loop and end matters for #351, the Brute's
ability design, which makes the stomp the only attack that stuns. A telegraph
needs a wind-up that can be held open for a variable time, and the loop does
that. The 0.83 s start fits inside the Brute's 1.4 s wind-up budget.

**Nothing uses the loop yet.** The C++ holds the last frame of the start clip
instead, because `EAnimationMode::AnimationSingleNode` plays one clip at a time
and switching to the loop mid-telegraph would add a second hard cut to the one
that already exists between the wind-up and the release. Playing start, then
loop, then end as one movement is the animation Blueprint's job, issue #387.

### How these were measured

`tools/probe_brute_animation.py`, run through `tools/run_editor_python.py`. It
reads `get_play_length()` on each asset inside the editor and prints it. Re-run it
after importing or replacing any of these:

```
python tools/run_editor_python.py tools/probe_brute_animation.py
```

It changes nothing. The results land in `game/Saved/Logs/run_editor_python.log`,
on the lines beginning `PROBE|`.

### The Succubus — Countess

**Re-measured 2026-08-20** with `tools/probe_succubus_animation.py` and
`tools/measure_animation_stride.py`, for issue #39, which builds this creature.
Every figure below was read from the asset. The nine ability clips recorded on
2026-08-07 all came back identical.

The mesh is `SM_Countess`, **180.8 cm tall**, on `S_Countess_Skeleton` with 16
material slots. Half its height is 90.4 cm, which is the capsule half-height
`ACataclysmSuccubusCharacter` uses.

**What the creature actually plays**, from `ACataclysmSuccubusCharacter`:

| Animation | Length | What plays it |
|---|:-:|---|
| `Primary_Attack_Normal` | 0.9000 | Soulfire's cast. Played as authored, started 0.344 s into the 0.5 s quick cast so its release at 0.156 s comes as the bolt is fired (issue [#2808](https://github.com/sdubois777/Cataclysm/issues/2808); it was a 1.3 s telegraph until then). Issue [#767](https://github.com/sdubois777/Cataclysm/issues/767) |
| `Cast` | 1.1333 | Wither the Living. **A different clip from the attack on purpose**: the design's counter to the curse is interrupting it, and a player cannot interrupt what they cannot tell apart from an ordinary attack |
| `Idle_Relaxed` | 42.3333 | Standing. **The longest idle in the project by four times**, against the Hellhound's 10.0 |
| `Jog_Fwd` | 1.8000 | Walking, at a play rate of 350 / 321.0 = 1.090 |
| `Death` | 1.6667 | Dying. **One clip, the fewest in the project** along with the Brute's |

**Measured and not used:**

| Animation | Length | Why not |
|---|:-:|---|
| `Primary_Attack_Fast_V1` | 0.6000 | Would have left 0.7 s of the 1.3 s telegraph Soulfire had until issue #2808 with the creature holding a pose |
| `Primary_Attack_Slow` | 1.5000 | Would fill the telegraph almost exactly at a play rate of 1.1538, and is the **only** primary attack in the pack that ships a separate recovery clip. Nothing here plays a recovery. Issue [#767](https://github.com/sdubois777/Cataclysm/issues/767) |
| `Primary_Attack_Slow_Recovery` | 1.3333 | The recovery that clip needs |
| `Idle_Straight` | 7.5000 | The alternative idle. `Idle_Pose`, `Idle_Additive` and `Idle_Facial` are all 7.5000 and are a pose and two additive layers rather than something to loop |
| `Jog_Fwd_Combat` | 1.8000 | Identical in length and in authored speed to `Jog_Fwd`; measured so the choice was made against numbers |
| `Sprint_Fwd` | 1.2333 | Nothing sprints. Authored at 399.4 cm/s |
| `Ability_Q` | 0.9667 | No ability uses a hero's ability clips; this creature has two casts and both are covered above |
| `Ability_E` | 1.1667 | |
| `Ability_RMB` | 1.3333 | |
| `Ability_Ultimate` | 3.1667 | Longer than the 2.6 s attack interval, so it could not be a basic attack even if something wanted it |
| `Hitreact_Fwd`, `_Bwd`, `_Left`, `_Right` | 1.0000 each | Nothing plays a hit reaction yet. Issue [#745](https://github.com/sdubois777/Cataclysm/issues/745) |

**The walk is the gentlest animation fit in the project.**
`tools/measure_animation_stride.py` reports **321.0 cm/s** on the -Y axis for
`Jog_Fwd`, with `Idle_Relaxed` reading 0.0 as the control -- which is what says
the method found the right axis on this rig rather than measuring nothing. The
designed speed is 350 cm/s, so the play rate is **1.090**, against the Imp's
1.699 and the 2.478 of the Hellhound's until 2026-12-24.

The -Y forward axis confirms the engine's usual character-mesh convention holds
for this rig, which is what the -90 degree yaw in `ResolveBody` relies on.

**Re-run the measurements after importing or replacing any of these:**

```
python tools/run_editor_python.py tools/probe_succubus_animation.py
python tools/run_editor_python.py tools/measure_animation_stride.py
```

Both change nothing. The results land in
`game/Saved/Logs/run_editor_python.log`, the first on lines beginning `PROBE|`.

### The Lich — the owner's Lich pack

**Read 2026-11-26 without the editor**, from the `SequenceLength`,
`NumFrames`, `RootMotion` and `bEnableRootMotion` asset registry tags stored in
each `.uasset` file's bytes in the main checkout's `game/Content/Lich`. The pack
is the owner's purchase and is gitignored like the Paragon packs, so a worktree
has none of it. **Every clip has root motion off and no notifies.**

The mesh is `SK_Lich`, the whole body with its cloth off; `Mesh/Separate_Mesh`
holds the same body in parts and is unused. **Its height was not measured**, so
`ACataclysmLichCharacter` borrows the Succubus's capsule, a judgement.

**What the creature plays**, from `ACataclysmLichCharacter`:

| Animation | Length | What plays it |
|---|:-:|---|
| `Anim_Attack4_Lich` | 1.0000 | Grave Bolt's quick cast. The only attack clip short enough for a bolt every second |
| `Anim_Attack2_Lich` | 2.4667 | Grave Burst, lined up so its release, 1.007 s in, falls as the 1.26 s wind-up ends |
| `Anim_Attack1_Lich` | 3.9333 | Raise the Fallen, lined up the same way |
| `Anim_Idle1_Lich` | 1.4667 | Standing |
| `Anim_WalkingF_Lich` | 1.1000 | Walking, at its authored rate: its stride was not measured |
| `Anim_Dead1_Lich` | 4.9667 | Dying. One clip |
| `Anim_Hit1_Lich` | 0.9333 | Struck from the front or from behind |
| `Anim_Hit2_Lich` | 1.0333 | Struck from the left or the right |

**Measured and not used:** `Anim_Attack3_Lich` (4.5667, the raise's
alternative), `Anim_Attack5_Lich` (3.7667), `Anim_Dodge_Lich` (1.9667),
`Anim_Idle2_Lich` (4.0000), `Anim_Idle3_Lich` (6.1667), `Anim_Run_Lich`
(3.3333), `Anim_WalkingB_Lich` (4.1000), `Anim_WalkingL_Lich` and
`Anim_WalkingR_Lich` (1.1333 each).

**NOT CONFIRMED, and to be checked by eye in the editor:** which attack clip is
a cast and which a strike, the frame each releases on, and whether the bones
carry the body forward. The attack clips are named only `Attack1` to `Attack5`
and were chosen by length. Each release moment is one named constant in
`ACataclysmLichCharacter.h` -- `GraveBoltReleaseSeconds`,
`GraveBurstReleaseSeconds`, `RaiseReleaseSeconds` -- so a correction is one line.

**Grave Burst's was read on 2026-12-21**, from the clip's file as War's five were:
the Lich leaps and comes down on its left hand, whose furthest reach and lowest
point are both at 1.007 s. The bolt's is left at 0.5 s, half of `Attack4`: its
hands give 0.43 to 0.50. The raise's is left at 2.0 s: `Attack1`'s left hand is
fastest and furthest at 0.78 s, but the raise's wind-up is as long as its
release, so a player's time to interrupt it would change too.

### The Hellhound — four bodies of our own

Since 2026-12-24. Made in Blender by `tools/models/hound_models.py`, `hound_rig.py` and `hound_clips.py` and brought in by
`hound_import.py`: `/Game/Models/Hellhound`, `SK_Hound_Starved`, `_Heavy`, `_Ram` and `_Long`, 1.04 to 1.33 m high. Each hound wears the
next. The four have the same joints by name but not of one length, so every movement is there for each, as
`Hound_<body>_<movement>` under `Clips`. Lengths in seconds:

| Movement | Length | Note |
|---|:-:|---|
| `Wait` | 3.20 | |
| `Prowl` | 2.00 | Made for 200 cm/s |
| `Notices` | 0.40 | Out of the prowl into the gallop, once; it stands for the first 0.14 s |
| `Run` | 0.42 | Made for 750 cm/s |
| `Afraid` | 0.36 | Fleeing, at the gallop's speed |
| `Bite_Left`, `Bite_Right` | 0.90 each | The teeth meet at 0.30 s |
| `Rush_WindUp` | 0.83 | Hellrush's warning, as long as it |
| `Rush` | 0.35 | The charge; two rounds are one charge |
| `Rush_End` | 0.60 | It brakes at the lane's end |
| `Struck_Front`, `_Back`, `_Left`, `_Right` | 0.33 each | Whole poses, not additive |
| `Stun`, `Stunned`, `Fall`, `Down`, `GetUp` | 0.30, 1.40, 0.35, 1.10, 0.45 | |
| `Death_GoesOn`, `Death_Thrown`, `Death_BurnsOut` | 1.30, 1.20, 1.60 | The first when it was running, one of the others when it stood |

`FCataclysmHellhoundBodies` names all of them. The bend into a curve is no movement: the game lays it over (`FCataclysmCurveBend`).
The mesh is set 40 cm back in its capsule, which stayed as it was.

### IggyScorch, which the Hellhound wore until 2026-12-24

**Re-measured 2026-08-20** with `tools/probe_hellhound_animation.py` and
`tools/measure_animation_stride.py`, for issue #39, which builds this creature.
Every figure below was read from the asset.

**THIS IS THE ONE PACK IN THE PROJECT THAT IS TWO CREATURES.** Iggy is a goblin
who rides Scorch, and the pack holds **one** skeletal mesh, `IggyScorch`, and one
skeleton for the pair. There is no Scorch half to load: of the pack's 144
animations, exactly two carry the `Scorch_` prefix and are not aim offsets, and
every other clip drives both. So `ACataclysmHellhoundCharacter` wore the rider
as well, and whether that is acceptable is issue
[#756](https://github.com/sdubois777/Cataclysm/issues/756).

**The mesh's 17 material slots say which creature each belongs to**, which is
what makes hiding the rider possible at all:

| Slots | Named | Whose |
|---|---|---|
| 0, 1, 6, 7, 8 | `M00_Mount_Front`, `M01_Mount_Rear`, `M06_Mount_Eyeshadow`, `M07_Mount_TearLine`, `M08_Mount_Eyes` | the mount |
| 2 | `M02_Mount_Oils`, material `M_OilPouch` | named for the mount; likely the rider's fuel strapped to it. **Look before deciding** |
| 3, 4, 5, 15, 16 | `M03_Items` through `M16_Thrower` | the rider's equipment and weapon |
| 9 to 14 | `M09_Pilot` through `M14_Pilot_GoggleGlass` | the rider |

**What the creature played**:

| Animation | Length | What plays it |
|---|:-:|---|
| `Scorch_Primary_Fire_Med` | 0.9667 | Maul, the bite. Fits the 1.1 s interval with 0.13 s to spare |
| `R_Ability_FireBreath_Start` | 1.1333 | Hellrush's wind-up, compressed to a play rate of 1.366 to fit inside 0.83 s. **The only compressed clip on this creature** |
| `IggyScorch_Idle_HS` | not measured | Standing, since issue #2976. `IggyScorch_Idle` (10.0000) is an ADDITIVE clip over `Idle_Pose`, which single-node play showed on the reference pose; `_HS` is a full pose of nearly the same size, read as its source |
| `Jog_Fwd` | 2.3000 | Walking, at a play rate of 750 / 302.6 = 2.478 |
| `Death_Front` | 1.6667 | Dying. One of two, drawn per death |
| `Death_Back` | 1.6667 | The other |

**Measured and not used:**

| Animation | Length | Why not |
|---|:-:|---|
| `Scorch_Primary_Fire_Fast` | 0.5333 | Would leave 0.57 s of the creature standing still between every bite |
| `R_Ability_FireBreath_Loop` | 3.1000 | Nothing holds a breath open |
| `R_Ability_FireBreath_End` | 1.7667 | |
| `R_Ability_Fire` | 6.0000 | Full uninterrupted breath |
| `IggyScorch_HitReact_Front` | 0.8333 | Nothing plays a hit reaction yet. Issue #745 |
| `IggyScorch_KnockBack` | 2.0000 | Nothing plays one when a creature is shoved |

**The walk is the tightest animation fit in the project.**
`tools/measure_animation_stride.py` reports **302.6 cm/s** on the -Y axis for
`Jog_Fwd`, with `IggyScorch_Idle` reading 0.0 as the control -- which mattered
more here than on any other rig, because this is the first one measured that is
two creatures and the IK foot bones could have been following either. The
designed speed is 750 cm/s, so the play rate is **2.478 against a ceiling of
2.5**. Nothing else in the project comes near it: the Abyssal Warden needs 0.994
and the Brute 1.11 to walk.

**There is no faster clip to switch to.** `Travelmode_Fwd` was measured as the
alternative and is *slower*, at 268.1 cm/s. So the creature will read as a
sped-up film rather than as a running animal, and the answers are an animation
Blueprint or a slower designed speed. **Only the project owner can judge whether
it needs one**: the automation command runs with `-nullrhi`.

**Nothing in the pack is a charge.** Hellrush plays the fire-breath start
instead, which is the closest existing motion, and its speed is therefore the
one number on this creature that was chosen rather than derived from a clip.

### The Wraith — the owner's Wraith pack (Death)

**Read 2026-11-26 without the editor**, from each asset's `SequenceLength` and `bEnableRootMotion` tags, for Death's
first creature of its own. **The pack is not Paragon art**: the owner bought it, and like the Paragon packs it lives
only in the main checkout at `game/Content/Wraith/`, gitignored, so a worktree has none of it.

**What it is.** `SK_Wraith` (the body, already in the Skin1 materials), four helms `SK_Wraith_Helm1` to `Helm4`, each a
skeletal mesh of its own that follows the body's pose, and five weapons as static meshes, the scythe
`SM_Wraith_Scythe` among them. `SK_Wraith_Skeleton` has a `scythe` bone, and the pack's own `BP_Wraith` attaches a
weapon "to its weapon bone" and the helm by `SetLeaderPoseComponent`. 84 clips, root motion off except the `_RM`
versions.

**What the creature actually plays**, from `ACataclysmWraithCharacter`. One look for every Wraith, as ruled: Skin1
with Helm1 and the scythe. **The Reaper alone differs** (issue
[#3502](https://github.com/sdubois777/Cataclysm/issues/3502)): it wears Helm2, and the pack's Skin4 on body, armour, helm and
scythe, so those four materials are in use; over them lie our own `M_FX_ReaperGlow` and `NS_Reaper_Glow`.

| Animation | Length | What plays it |
|---|:-:|---|
| `Anim_Wraith_Scythe_Attack2` and `_Attack5` | 1.667 s each | Reap, alternating, at 1.33 inside the 1.25 s interval |
| `Anim_Wraith_Ghost_PhaseDash_InPlace` | 1.458 s | Phase Dash, across its 0.69 s wind-up and 0.7 s run |
| `Anim_Wraith_Ghost_SoulGrab` | 2.292 s | Soul Grab, across its 1.54 s wind-up |
| `Anim_Wraith_idle1Weap` | 2.458 s | standing, holding the scythe |
| `Anim_Wraith_FlyingForwardWeap` | 0.792 s | moving, at its authored speed: a hovering body has no planted foot to slide |
| `Anim_Wraith_gethit1`, `Hit_Back`, `Hit_Left`, `Hit_Right` | 1.208 s each | the four flinches, front, back, left, right |
| `Anim_Wraith_FlyingDeath1` and `2` | 2.458 s each | its two deaths |

**Not measured, and said so.** The mesh's height (the capsule's half-height of 88 cm is a judgement), the swings'
strike moments (they land at once, as the Hellhound's bite does, issue #783). `Ghost_Appear` (1.958 s) plays once
when a rule has raised the Wraith (`bRisenFromTheDead`), on its first tick after, and it does not act until it ends.

### The Rift Duelist — the owner's Alien5Remake pack (the Void)

**Read 2026-12-21 without the editor**, for the Void's first creature of its own. From the bytes of the `.uasset` files
in the main checkout's `game/Content/Alien5Remake`: the skeleton's reference pose, the mesh's imported bounds, and each
clip's length and raw keys. Where the hands and the feet are through each clip was worked out from those, and the three
rules are `tools/measure_attack_impact.py`'s own functions, called on them. The script that did it is not in the
repository. The pack is the owner's purchase and is gitignored, so a worktree has none of it.

**What it is.** `SK_Alien5Remake`, 93 bones, a person's skeleton with a sword in each hand, in the materials
`M_Alien5Remake_Skin3` and `M_Alien5Remake_Sword_Skin3`. **187.6 cm tall**: imported box extent 75.6 by 51.3 by 93.78
cm, its pivot at its feet, which point along +Y as the -90 degree turn of every dressed creature's mesh expects. Its
capsule is a half height of 93.8 cm, half the mesh, and the model's radius of 48 cm. No clip it plays moves the root, is
additive or has root motion.

**What the creature plays**, from `ACataclysmRiftDuelistCharacter`. Each clip's file is `Anim_<name>_Alien5Remake`:

| Clip | Length | What plays it |
|---|:-:|---|
| `Roll` | 1.967 s | Twin Cut's roll, across its 0.97 s wind-up, 2.02 times as fast as authored |
| `Attack1` | 1.933 s | Twin Cut's first cut, the right sword, 2.5 times as fast so it lands as the wind-up ends |
| `Attack2` | 2.033 s | Twin Cut's second cut, the left sword, as authored, begun 0.18 s after the first lands and stopped once the creature moves again |
| `Attack3` | 0.400 s | Quick Cut, the left sword |
| `Kick` | 0.967 s | Quick Cut's other half, a low spinning kick |
| `Iddle1`, the pack's spelling | 16.067 s | standing |
| `Run2` | 0.600 s | moving, as authored |
| `Gethit1` | 0.933 s | struck from in front or from behind |
| `Gethit2` | 1.033 s | struck from either side |
| `Dead1`, `Dead2` | 2.133 s, 3.667 s | its two deaths |

**The roll does not carry the body**: through the whole clip it stays within 18 cm of where it began, so the game moves
the creature. It crouches until 0.33 s, dives until 0.66 s, is on its back at about 1.1 s, has its feet under it again
from about 1.4 s and stands upright at about 1.9 s. At 2.02 times that speed it leaves the ground at about 0.16 s and is
on its feet at about 0.70 s of the 0.97 s wind-up, and the game moves it from 0.15 to 0.70 s.

**Not measured, and said so.** `Run2`'s stride: the same reading puts its planted foot at about 301 cm/s, which reads
low, and the creature runs at 500, so its feet may slide. It plays as authored, as War's creatures' jogs do. Which side
`Gethit1` and `Gethit2` were made for is a judgement from their names. **Nobody has seen any of it play.**

**Read and not used:** `Attack4` (0.967 s, four cuts in one clip), `Roll_Back` (1.967), `Turn180` (1.633), `Walking`
(1.167), `WalkingB` (1.733), `WalkingL` and `WalkingR` (1.133 each), `Run1` (0.767), `Iddle2` (1.467) and `Iddle3`
(4.000).

### The Voidling — the melee lane minion in its Dusk colours (the Void)

**It is worn only while `Cataclysm.OwnBodies` is 0, or without the files of the bodies of our own**, which are worn in play.

**Read 2026-12-21 without the editor**, for the Void's second creature of its own. `Minion_Lane_Melee_Dusk` names the
skeleton the Imp's clips are made for, `Minion_Lane_Core_Skeleton`, and the pack ships no animations under
`Dusk_Minions`. So the creature plays the Imp's, from `Down_Minions/Animations/Melee`: the five swipes `Attack_A_SetA` to
`Attack_E_SetA`, `NonCombat_Idle`, `NonCombat_JogFwd_B`, the five deaths and the four hit reactions. Their lengths, and
the moments the swipes connect, are the Imp's above; nothing was measured again.

**It is worn at 0.7 of the size it was authored, a judgement**, so that a voidling reads as smaller than an Imp, which
wore the pack's Dawn minion at full size until 2026-12-23. The Imp's own bodies are lower than it, 1.04 to 1.12 m. **The Dusk mesh is 171.5 cm tall as authored**, 4.4 cm less than the Imp's: the
test `Cataclysm.Voidling.ItWearsTheDuskMinionAndHidesThePlaceholder` measured it in the editor on 2026-12-21. So a voidling
stands 120 cm. Its capsule was made from the Imp's height before that and is 123 cm tall.

A smaller body takes a shorter stride, so its walk at 650 cm/s plays at 650 ÷ (382.6 × 0.7) = 2.427, under the ceiling of
2.50. Below 0.68 it would need more than the ceiling and its feet would slide; `CataclysmVoidlingCharacter.h` does not
compile then. The Imp's shoulders, 63.5 cm across, would be 44.5 cm at that size, narrower than the 60 cm the designed body
radius gives both creatures; nobody has measured the Dusk mesh's.

**Nobody has seen it in the game.**

### The Watcher, the Angler and the dropped eye — bodies of our own (the Void)

**The Watcher and the Angler are our own models (2026-12-24)**, made by the scripts in `tools/models` and brought in by
`void_creature_import.py` into `game/Content/Creatures`. A dropped eye is drawn as the Void's eye (`SM_Void_Eye`), and wears the Voidling's body at half its size only while that is not there. One
table, `CataclysmVoidBodies.cpp`, names each body's mesh, clips, the moment each clip strikes, sizes and bones; no rule of the
three names any of them. The moments and sizes were measured in Blender when the clips were written.

### The Abyssal Warden — Grux, molten

**Re-measured 2026-08-09** with `tools/probe_warden_animation.py`, and extended
past the attack clips because issue #490 builds this creature and two of its
three animations were not recorded here at all. Every figure below was read from
the asset. `GruxMolten` shares `Grux_Skeleton` with the base Grux mesh, so every
clip plays on it without retargeting.

**What the creature actually plays**, from
`ACataclysmAbyssalWardenCharacter`:

| Animation | Length | What plays it |
|---|:-:|---|
| `PrimaryAttack_LA_Fast` | 0.6333 | The first half of its basic attack |
| `PrimaryAttack_RA_Fast` | 0.6333 | The second half. Joins the clip above at **0.01 cm** |
| `PrimaryAttack_RA_Recovery` | 0.8333 | Returns it to a neutral stance. **2.1000 s for all three**, inside the 2.4 s interval with 0.3 s to spare |
| `Ultimate_Roar` | 1.4000 | Molten Roar. Fits inside the 2.0 s wind-up at authored speed, with 0.6 s of held pose after it |
| `Idle` | 24.3333 | Standing |
| `Jog_Fwd` | 1.5333 | Walking, at a play rate of 280 / 281.6 = 0.994 |
| `Death_A` | 1.6667 | Dying. One of two, drawn per death |
| `Death_B` | 1.6333 | The other. Measured 2026-08-19 for issue #522 |

**One basic attack is three clips, and the reason is measured.**
`tools/measure_warden_recovery.py` compares each clip's last pose against the
idle's first, which is the size of the jump a player sees when the animation
switches:

| Clip | How far its end is from the idle |
|---|:-:|
| `PrimaryAttack_LA` | 151.18 cm |
| `PrimaryAttack_RA` | 161.78 cm |
| `PrimaryAttack_LA_Recovery` | 16.92 cm |
| `PrimaryAttack_RA_Recovery` | 24.12 cm |
| `Ultimate_Roar` | **0.39 cm** — it already returns to neutral, so it needs no recovery |

**The fast variants were chosen over the full-speed ones by measurement.**
`LA_Fast` into `RA_Fast` joins at 0.01 cm; the full-speed pair joins at 12.57.
And only the fast pair leaves room for a recovery: left, right and a recovery at
full speed is 3.100 s against a 2.4 s interval and would need a play rate of
1.29.

**Two authored swings fit inside one attack interval, and this is the only one of
the seven that manages it.** 1.1333 + 1.1333 is 2.2667 against a 2.4 second
interval, so the pair fits with 0.1333 seconds to spare and neither clip is
compressed.

**The rest of the attack set**, measured and unused:

| Animation | Length | Note |
|---|:-:|---|
| `PrimaryAttack_Start` | 0.5667 | |
| `PrimaryAttack_LA_Fast` / `RA_Fast` | 0.6333 | |
| `PrimaryAttack_RB` | 0.8667 | |
| `PrimaryAttack_LA_Recovery` / `RA_Recovery` | 0.8333 | |
| `PrimaryAttack_LB` | 1.0667 | |
| `PrimaryAttack_FourStrikes` | 3.7000 | Exceeds the 2.4 s interval. Usable at a play rate of 1.54, under the 2.50 ceiling |

**The charge clip plays through the charge's run.** `Stampede` is 0.7000 seconds
and `Stampede_Knockup` is 1.5333. The 0.7000 second clip is what decided the
design should be a charge rather than a leap: a leap has to be stitched from
five clips. Until issue #2809 it played through the 0.83 second wind-up and the
run showed the idle; since the coordinating session's ruling J2 of 2026-11-21 the
wind-up holds its first frame and the run, which lasts its 0.70 seconds, plays it.
This paragraph said nothing could play it, from before issue #491 built the charge.

| Animation | Length | Note |
|---|:-:|---|
| `Bound` | 0.0333 | **A single pose, not a leap.** Its name suggests otherwise |
| `Jump_Start` | 0.3333 | |
| `Jump_Up` | 0.3333 | |
| `JumpApex` | 0.2000 | |
| `Jump_Mid` | 0.3000 | |
| `Jump_Loop` | 1.3333 | |
| `Jump_Fall` | 1.3333 | |
| `Jump_Land` | 0.9000 | |
| `Attack_Melee_Air` | 1.0000 | |
| `Stampede` | 0.7000 | The charge. Plays through the 0.70 s run at its authored rate; the wind-up holds its first frame (issue #2809) |
| `Stampede_Knockup` | 1.5333 | A charge that knocks the target up. Nothing can knock the player back yet, issue #310 |

**The four hit reactions are additive and one thing is not.** `HitReact_Front`
and `HitReact_Back` are 0.8667 seconds and both are
`AAT_LOCAL_SPACE_BASE`, so the one-clip-at-a-time playback path cannot play them
on their own — they need a layer to be added onto, which is animation Blueprint
work. `Knock_Up` is 2.0000 seconds and `AAT_NONE`, so it can be played directly.

**No animation Blueprint exists for this creature.** `ABP_Brute` was authored by
hand in the editor, and `tools/probe_brute_animation.py` established that
Unreal's Python exposes no way to connect two animation graph pins, so one
cannot be generated. `ACataclysmAbyssalWardenCharacter::ResolveAnimationBlueprint`
therefore falls back to the single-clip animation mode: the swing and the roar are
visible, and walking does not blend, so the creature slides rather than steps.

### The Gatekeeper — Sevarog

**Re-measured 2026-08-20** with `tools/probe_gatekeeper_animation.py`, for issue
[#759](https://github.com/sdubois777/Cataclysm/issues/759), which builds this
creature. Every one of the eighteen clips recorded on 2026-08-07 came back
identical.

The mesh is `Sevarog`, **311.1 cm tall**, on `Sevarog_Skeleton` with 6 material
slots. Half its height is 155.53 cm, which is the capsule half-height
`ACataclysmGatekeeperCharacter` uses and **by far the largest in the project** --
the Corrupted Sentinel, the next tallest, is 98.1.

**What the creature actually plays**, from `ACataclysmGatekeeperCharacter`:

| Animation | Length | What plays it |
|---|:-:|---|
| `Swing1_Medium` | 1.1333 | Dread Cleave, across its 0.9714 s wind-up at a play rate of 1.1667 |
| `Soul_Siphon` | 1.8333 | Soulfall, at its authored speed. Its strike is 0.252 s in (the hammer's peak speed, read 2026-12-23), so it starts 1.005 s into the 1.2571 s wind-up |
| `Subjugation` | 2.8667 | Call the Damned. **No wind-up to fit** -- a Summon draws no marker -- so it plays at its authored speed |
| `Ultimate_Swing_120fps` | 2.6333 | Soul Harvest, at its authored speed. Its strike is 0.823 s in (the hammer's peak speed, read 2026-12-23), so it starts 1.177 s into the 2.0 s wind-up. Issue [#779](https://github.com/sdubois777/Cataclysm/issues/779): the pack authors this ultimate as three clips and only this one is played |
| `Idle` | 8.9000 | Standing |
| `Jog_Fwd` | 9.0000 | Walking. **The play rate is a placeholder of 1.0 and not a derivation.** See below |
| `Death_front` | 0.9667 | Dying. **One clip, the fewest in the project** along with the Brute's and the Succubus's |

**THE WALK SPEED COULD NOT BE MEASURED, AND THE PLAY RATE IS A GUESS.**
`tools/measure_animation_stride.py` **failed its own control** on this rig: run on
2026-08-20 it reported 0.0 cm/s for `Walk_Fwd`, `Jog_Fwd` and `Run_Fwd`, and
**14.7 cm/s for `Idle`**, which is the control and must read zero. Wrong in both
directions, so none of its numbers may be used. Issue
[#778](https://github.com/sdubois777/Cataclysm/issues/778) carries the evidence.

`tools/probe_gatekeeper_foot_bones.py`, written to find out why, measured how far
each leg bone really travels across each clip:

| Clip | `ik_foot_l` travel | `foot_l` travel | `pelvis` travel | Animated tracks |
|---|:-:|:-:|:-:|:-:|
| `Walk_Fwd` | **0.00 cm** | 0.00 cm | 5.64 cm | 127 |
| `Run_Fwd` | **0.00 cm** | 0.00 cm | 5.64 cm | 127 |
| `Jog_Fwd` | 27.01 cm | 0.00 cm | 27.46 cm | 155 |
| `Idle` | **159.52 cm** | 0.00 cm | 13.10 cm | 155 |

**`Walk_Fwd` and `Run_Fwd` animate no leg bone at all** -- every foot, calf and
thigh reads 0.00 cm across the whole 1.6 seconds, and both carry 127 animated
tracks where the other two carry 155. They appear to be partial clips rather than
complete ones, and should not be reached for again without checking. `Jog_Fwd` is
the only locomotion clip whose feet move, which is why it is the one in use.

**Measured and not used:**

| Animation | Length | Why not |
|---|:-:|---|
| `Swing1_FAST_v2` .. `Swing3_FAST_v2` | 0.5333 | Shorter than the 0.9714 s wind-up, so the creature would hold a pose |
| `Swing1_120fps` .. `Swing3_120fps` | 1.0000 | Would fit, and `Swing1_Medium` fills the wind-up more completely |
| `Swing2_Medium`, `Swing3_Medium` | 1.1333 | The pack ships three swing chains; only one is played today. Alternating them the way the Corrupted Sentinel alternates its two firing clips would stop continuous swinging reading as one clip looping |
| `Swing1_Slow` .. `Swing3_Slow` | 1.7000 | Needs a play rate of 1.7501 to fit the wind-up |
| `Ultimate_Targeting` | 0.8667 | The start of the three-clip ultimate. Issue [#779](https://github.com/sdubois777/Cataclysm/issues/779) |
| `Ultimate_Targeting_Loop` | 2.2333 | The hold of it |
| `Knock_back` | 2.6667 | Nothing knocks this creature back |
| `Walk_Fwd`, `Run_Fwd` | 1.6000 each | Animate no leg bone. See above |
| `Sprint_Fwd` | 4.0000 | Nothing sprints |
| `Idle_additive` | 8.9000 | An additive layer rather than something to loop |
| `Hitreact_Front`, `_Back`, `_Left`, `_Right` | 1.7667, 1.9000, 1.9667, 1.5667 | Nothing plays a hit reaction yet. Issue [#745](https://github.com/sdubois777/Cataclysm/issues/745) |
| `Stage_1` .. `Stage_4` | 0.0333 each | Single marker poses. **This creature has three phases, not four**, so at best three could be used, and nothing plays one today |

Three swing chains at four speeds each give a boss enough distinct motion to read
as having phases. The targeting animation splitting into a start and a hold is
the same shape the Brute's stomp has, and is what a telegraph needs.

**Re-run the measurements after importing or replacing any of these:**

```
python tools/run_editor_python.py tools/probe_gatekeeper_animation.py
python tools/run_editor_python.py tools/probe_gatekeeper_foot_bones.py
```

Both change nothing. The results land in
`game/Saved/Logs/run_editor_python.log`, on lines beginning `PROBE|`.

### The Psyker — PsykerEpic (the Demonic Cataclysm's boss)

**Measured 2026-12-04** with `tools/measure_psyker_clips.py`, for issue
[#3037](https://github.com/sdubois777/Cataclysm/issues/3037), slice S4. It reads and
changes nothing; its lines begin `PSYKER|` and `IMPACT|` in
`game/Saved/Logs/run_editor_python.log`. The pack is in the main checkout only.

The mesh is `SK_PsykerEpic`, **285.6 cm tall**: imported box extent 130.7 by 68.4 by
142.8 cm, its pivot at its feet. **Its capsule is a half height of 142.8 cm and a
radius of 70 cm**, the half height from the box and the radius a judgement of the
coordinating session (2026-12-04), about the box's 68.4 cm half-depth.

**No clip carries an animation notify.** All 42 in `/Game/PsykerEpic/Animations` were
listed, `Attack7_Flying` among them, and every one read "none". The proposal's
reading of a `Hit` notify on `Attack7_Flying` was wrong.

**When each attack strikes**, by the three rules of `tools/measure_attack_impact.py`
(peak speed, furthest reach, lowest point). The control, `Iddle1`, peaks at 10 cm/s:

| Clip | Length (s) | Strike (s) | Rules | What plays it |
|---|:-:|:-:|---|---|
| `Attack1` | 2.500 | 0.672 | peak speed and lowest point agree | Hurled Ruin, delayed 0.328 s at rate 1 so its strike lands as its 1.0 s wind-up ends |
| `Attack2` | 2.000 | 0.146 | peak speed and furthest reach agree | Nothing. A spare |
| `Attack3` | 2.167 | -- | **the three disagree**, 1.04 s apart | Nothing |
| `Attack4` | 2.500 | 0.172 | peak speed and furthest reach agree; lowest point at 1.000 | Psychic Echo's cast. Not lined up: the echo times its own eruption |
| `Attack5` | 3.000 | 0.994 | peak speed and furthest reach agree | Psychic Collapse (P3), started so its strike lands as its wind-up (1.4 s to 2.0 s) ends |
| `Attack6` | 1.625 | 0.518 | peak speed and furthest reach agree | Mind Lash, delayed 0.739 s at rate 1 so its strike lands as its 1.257 s wind-up ends |
| `Attack7_Flying` | 2.500 | 0.172 | as `Attack4`'s, except its lowest point is at 1.125 | Dive (P2): played at its authored speed, started so its lowest point is in the middle of the dive |

Every clip choice above was chosen from the measured strike times, provisional until
the owner has seen it play. `ACataclysmPsykerCharacter` holds the two strikes it lines
up as `MindLashStrikeSeconds` and `HurledRuinStrikeSeconds`, and
`tools/tests/test_psyker_matches_the_design.py` pins them to this table.

**Re-run the measurement after importing or replacing the pack:**

```
python tools/run_editor_python.py <absolute path to tools/measure_psyker_clips.py>
```
