"""Every committed map with a navigation bounds volume saved its collision.

WHAT GOES WRONG WITHOUT THIS, AND ONLY IN A PACKAGED GAME. A navigation mesh is
built inside an `ANavMeshBoundsVolume`. In the editor the volume is sized from
its brush's polygons; a packaged game has no polygons and sizes it from the
brush's collision, a `BrushBodySetup` holding a convex element. Saved without
one, the volume is a point there and the mesh covers almost none of the floor,
while every check made in the editor reads full size. Issue #3053 found it in
`L_Dungeon`; issue #3069 found it again in `L_Sandbox`, because only the
dungeon was regenerated after the authoring helper learned to build the
collision.

HOW IT READS A BINARY MAP. A saved package lists, in its name table, the name of
every class and property it serialises. The collision brings `BrushBodySetup`
and `KConvexElem` with it, and a map saved without collision has neither. So
the names are searched as bytes; nothing here parses the package. The C++ test
`Cataclysm.DungeonFloor.TheSandboxLevelsBoundsVolumeCarriesCollisionTheSizeOfItsBrush`
loads the level and measures the collision's size, which this cannot.

WHAT CONTINUOUS INTEGRATION SEES. The maps are stored in Git LFS and the hosted
job does not fetch LFS, so there every map is a pointer file of about 130 bytes.
Each map's case recognises one and skips with a reason that says so. Only a run
on a checkout holding the real map bytes checks anything.
"""

from __future__ import annotations

import pathlib

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
MAPS = REPO_ROOT / "game" / "Content" / "Maps"
LFS_POINTER_START = b"version https://git-lfs.github.com/spec/"

# The class whose presence means the map has a navigation bounds volume, and the
# names its collision brings into the name table.
VOLUME_NAME = b"NavMeshBoundsVolume"
COLLISION_NAMES = (b"BrushBodySetup", b"KConvexElem")


def committed_maps() -> list[pathlib.Path]:
    return sorted(MAPS.glob("*.umap"))


def test_the_maps_folder_holds_the_maps_this_checks() -> None:
    """CONTROL: an empty glob would make every case below vanish, not fail."""
    names = {path.name for path in committed_maps()}
    assert {"L_Dungeon.umap", "L_Sandbox.umap"} <= names, (
        f"game/Content/Maps holds {sorted(names)}; the two levels with a "
        f"navigation bounds volume are not both there"
    )


@pytest.mark.parametrize("path", committed_maps(), ids=lambda p: p.name)
def test_a_maps_bounds_volume_carries_collision(path: pathlib.Path) -> None:
    data = path.read_bytes()
    if data.startswith(LFS_POINTER_START):
        pytest.skip(f"{path.name} is an LFS pointer, not the map "
                    f"({len(data)} bytes); run with the LFS files checked out")
    if VOLUME_NAME not in data:
        return  # no navigation bounds volume, so nothing to size
    missing = [name.decode() for name in COLLISION_NAMES if name not in data]
    assert not missing, (
        f"{path.name} has a NavMeshBoundsVolume but its name table lacks "
        f"{missing}: the volume was saved without collision, so a packaged "
        f"game sizes it as a point. Regenerate the map with the generator that "
        f"authors it (tools/generate_dungeon_map.py for L_Dungeon, "
        f"tools/generate_input_assets.py for L_Sandbox)."
    )
