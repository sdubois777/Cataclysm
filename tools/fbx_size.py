"""How large a model in a binary .fbx file is, read without Blender and without Unreal.

`tools/import_machines.py` compares what Unreal made with it. Only what Blender writes for one model is read: the corners of
every mesh in the file, in centimetres and in the model's own axes, where Z is up.
"""

from __future__ import annotations

import pathlib
import struct
import zlib

BEGINS = b"Kaydara FBX Binary  \x00"
#: From this version on a node's three numbers are eight bytes long and not four.
LONG_FROM = 7500
ONE = {"C": "<?", "Y": "<h", "I": "<i", "F": "<f", "L": "<q", "D": "<d"}
MANY = {"f": "f", "d": "d", "l": "q", "i": "i", "b": "b"}


def _properties(data, at, count):
    found = []
    for _ in range(count):
        kind = chr(data[at])
        at += 1
        if kind in ONE:
            found.append(struct.unpack_from(ONE[kind], data, at)[0])
            at += struct.calcsize(ONE[kind])
        elif kind in "SR":
            (length,) = struct.unpack_from("<I", data, at)
            found.append(data[at + 4 : at + 4 + length])
            at += 4 + length
        elif kind in MANY:
            number, packed, length = struct.unpack_from("<III", data, at)
            raw = data[at + 12 : at + 12 + length]
            found.append(struct.unpack(f"<{number}{MANY[kind]}", zlib.decompress(raw) if packed else raw))
            at += 12 + length
        else:
            raise ValueError(f"a property of the kind '{kind}'")
    return found, at


def _nodes(data, at, end, long):
    """Every node between two places, the ones inside others too, as its name and what it holds."""
    head = "<QQQB" if long else "<IIIB"
    while at < end:
        stop, count, _, length = struct.unpack_from(head, data, at)
        if not stop:
            return
        at += struct.calcsize(head)
        name = data[at : at + length].decode()
        holds, at = _properties(data, at + length, count)
        yield name, holds
        if at < stop:
            yield from _nodes(data, at, stop, long)
        at = stop


def _all(path, wanted):
    """What every node of this name in the file holds first."""
    data = pathlib.Path(path).read_bytes()
    if not data.startswith(BEGINS):
        raise ValueError(f"{path} is no binary .fbx file")
    (version,) = struct.unpack_from("<I", data, 23)
    return [holds[0] for name, holds in _nodes(data, 27, len(data), version >= LONG_FROM) if name == wanted]


def lowest_piece(path):
    """The lowest upward number in the model's second row of picture places, where Death's models say which piece a corner belongs to. As it stands in the
    file: Unreal's importer makes 1 minus this number of it."""
    rows = _all(path, "UV")
    if len(rows) != 2:
        raise ValueError(f"{path} has {len(rows)} rows of picture places and not 2")
    return min(rows[1][1::2])


def corners(path):
    """The lowest and the highest corner of the model, as (x, y, z) each."""
    points = _all(path, "Vertices")
    if not points:
        raise ValueError(f"{path} holds no mesh")
    return tuple(tuple(pick(pick(one[axis::3]) for one in points) for axis in range(3)) for pick in (min, max))


def in_unreal(low, high):
    """The same two corners as Unreal has them: Y goes the other way."""
    return (low[0], -high[1], low[2]), (high[0], -low[1], high[2])
