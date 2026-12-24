# Source art for the particle effects

Which imported texture each authored Niagara system draws with. This is the
effects equivalent of `enemy-source-assets.md`, which does the same job for the
seven enemies and their Paragon meshes.

**Five packs are installed and none of them is in git.** They sit directly under
`game/Content/`, and `.gitignore` excludes each one inside the fenced block
between `# THIRD-PARTY-PACKS-BEGIN` and `# THIRD-PARTY-PACKS-END`, which
`tools/third_party_content.py` parses. Issue #557 put the first one there. This file
is the record of what they are.

**No file of ours under `game/Content/` names a pack's file since 2026-12-23.** The five general effects,
`M_HazardGround` and two materials of theirs were the last. `tools/generate_general_effects.py` and
`tools/generate_hazard_ground_material.py` build them from our own pictures, and
`tools/tests/test_no_file_names_a_bought_pack.py` keeps it so. What the game still loads from a pack by path is in the
table's last column.

## The five packs

| Folder under `game/Content/` | Installed | Size | What this project takes from it |
|---|---|---|---|
| `_SplineVFX/` | 2026-08-14 | 75 MB | The Death boss's Soul Siphon plays its `NS_Spline_ElectricLightning`, unchanged (`CataclysmSplineEffect.cpp`) |
| `SplineEffect2/` | 2026-08-22 | 63 MB | Nothing since 2026-12-23 |
| `Vefects/` | 2026-08-22 | 356 MB | Nothing since 2026-12-23. Three packs in one folder: Easy Shockwaves VFX, Free Fire and Zap VFX |
| `Knife_light/` | 2026-08-22 | 41 MB | Nothing since 2026-12-23 |
| `V1_Pack/` | 2026-11-30, by the folder's date | 608 MB | "V1 - Combat VFX [Top-Down]". No skill plays one of its systems since 2026-12-23. Only `tools/effect_shots.py` plays them, unchanged and never opened, for comparison. `docs/Niagara_Conventions.md` section 3 says why this pack is the exception |

**The 2026-08-22 three were installed by the project owner** through the editor's
Fab tab, in answer to issue #811. They could not be installed from here: the Fab
tab is a web page embedded in the editor and exposes no widgets to the editor's
own UI automation, and the desktop mouse control refuses to attach to the Unreal
Editor because it has no Start menu entry. The Epic Games Launcher's own Fab
Library was tried instead and its **Add To Project** button reports "No
compatible user projects found" for every pack, including one already installed,
because the launcher's project list is empty for this project. So installing a
pack is an operator step.

**One of them changed `game/Cataclysm.uproject`.** A pack enabled the
`MovieRenderPipeline` plugin and stripped the file's trailing newline. The plugin
was left enabled rather than reverted, because a pack that asked for it may load
its own content with it, and disabling it would be undone by the next install.

## The first pack, in detail

| What | Value |
|---|---|
| Folder under `game/Content/` | `_SplineVFX/` |
| Installed | 2026-08-14, through the editor's Fab tab |
| Size on disk | 75 MB |
| Assets | 112 `.uasset` files |
| Textures | 41, all under `_GenericSource/Texture/` |
| Top-level folders | `Demo/`, `NS/`, `_GenericSource/` |

## Installing more from Fab

The project owner is signed into Fab in the editor. Use the **Add to project**
button on the editor's Fab or Library tab. Do not ask them for credentials.

After installing anything, add the folder it created to the fenced block in
`.gitignore`, or the pack lands in git and the repository grows by its whole
size.
