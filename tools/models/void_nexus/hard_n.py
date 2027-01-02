"""The second of the Nexus's two tables: how far his hard parts slide in his skin over all movements, in the game's centimetres.

    python hard_n.py <folder of the light body> [-v]

A tooth, plate, lid or claw that slides in the skin is the fault the owner named on 2026-12-24 ("those big bone spikes ... shifting through his
skin"). For each kind: how far the middle of its foot and the worst corner of its foot's edge leave the skin they stand in, in the worst picture
of all movements as the game plays them (`nexus_moves.py`, ten pictures a second), and how many of the kind pass a centimetre. `-v` names the
twelve worst. It needs no Blender.
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path[:0] = [str(HERE / "nobpy"), str(HERE), str(HERE.parent)]
import hard_parts as ro  # noqa: E402
import nexus_moves as moves  # noqa: E402
import numpy as np  # noqa: E402

#: The parts that are skin, by the beginning of their names: as `nexus_light.py` hands them to the maker.
SKINS = ("body", "maw", "arm", "floor", "front", "back")


def main(folder, wordy):
    q = np.load(folder / "nexus.npz")
    corners, faces, shares = q["corners"].astype(float), q["faces"], q["weights"].astype(float)
    names = [str(b) for b in q["bones"]]
    parts = [tuple(map(str, p)) for p in q["parts"]]
    one = [(a, str(b), str(c)) for a, b, c in ro.one_skin(parts, [p[0] for p in parts if p[0].split("_")[0] in SKINS])]
    place = {n: q["at"][k] for k, n in enumerate(names)}
    of, clips = moves.Moves(folder), {}
    for clip, row in moves.CLIPS.items():
        count = max(int(round(row.seconds * 10)), 2)
        clips[clip] = [of.bones(clip, row.seconds * i / count) for i in range(count + 1)]
    print(len(clips), "movements,", sum(map(len, clips.values())), "pictures")
    got, feet, loose = ro.slips(corners, faces, shares, one, names, place, clips)
    print(len(feet), "hard parts stand in the skin,", len(loose), "float")
    kinds = {}
    for k, foot in enumerate(feet):
        kinds.setdefault(foot.part, []).append(k)
    for kind, ks in kinds.items():
        for z, what in enumerate(("middle of the foot", "its worst edge")):
            far = {clip: g[:, ks, z] for clip, g in got.items()}
            worst = max(far, key=lambda clip: far[clip].max())
            i, k = np.unravel_index(far[worst].argmax(), far[worst].shape)
            each = np.max([g.max(0) for g in far.values()], 0)
            print(f"  {kind:7s} {len(ks):4d}, {what:18s}: worst {far[worst].max():6.2f} cm (no {feet[ks[k]].number}, {worst}, picture {i} of {len(far[worst]) - 1}); "
                  f"over 1 cm {int((each > 1).sum())}, over 0.5 cm {int((each > 0.5).sum())}")
            if wordy:
                for n in np.argsort(-each)[:12]:
                    where = max(far, key=lambda clip, n=n: far[clip][:, n].max())
                    print(f"      no {feet[ks[n]].number}: {each[n]:.2f} cm in {where}, it stands at {np.round(corners[feet[ks[n]].ends[:, 0]].mean(0)).astype(int).tolist()}")


if __name__ == "__main__":
    main(pathlib.Path(sys.argv[1]), "-v" in sys.argv)
