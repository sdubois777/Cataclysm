"""Bone and grave linen's pictures in the inventory, made as `player_mail_items.py` makes the mail's: the same arguments, lamps, lens and ground.

    python C:/Projects/Cataclysm/.claude/windows/blender_slot.py --background --factory-startup --python tools/models/player_bone_items.py -- <work folder> <out folder> [Slot ...]

What is this set's own: THE COAT IS SEEN FROM BEHIND, where its spine and ribs are, and the shawl is shown whole.
"""

from __future__ import annotations

import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import gear_look_bone as look  # noqa: E402
import player_mail_items as mail  # noqa: E402

mail.look = look
mail.POSE = {"Head": (30, 14), "Shoulders": (24, 24), "Chest": (158, 6), "Hands": (20, 4), "Belt": (-24, 22), "Pants": (-28, 6), "Boots": (38, 20)}
mail.side_by_side = lambda points: points

if __name__ == "__main__" and "--" in sys.argv:
    mail.main(sys.argv[sys.argv.index("--") + 1:])
