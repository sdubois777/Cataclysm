"""The script that writes every creature's rest pose names the bodies the game wears, and none of a pack we may not open."""

import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))

import write_rest_poses  # noqa: E402

CHARACTERS = pathlib.Path(__file__).resolve().parents[2] / "game" / "Source" / "Cataclysm" / "Character"


def worn():
    """Every model with a skeleton that a character's code names, by the file's own name for the creature."""
    found = {}
    for file in CHARACTERS.glob("Cataclysm*Character.cpp"):
        for text in re.finditer(r'TEXT\(((?:\s*"[^"]*")+)\)', file.read_text(encoding="utf-8")):
            path = "".join(re.findall(r'"([^"]*)"', text[1]))
            # A path under Mesh or Meshes that names its object; helms and weapons are no bodies.
            if re.match(r"/Game/.*/Mesh(es)?/[^/]+\.[^/]+$", path) and not re.search(r"Helm", path):
                found.setdefault(file.name[len("Cataclysm"):-len("Character.cpp")], set()).add(path.split(".")[0])
    return found


def test_every_body_the_game_wears_is_read_unless_its_pack_is_forbidden():
    bodies = {path for path, _ in write_rest_poses.BODIES.values()}
    in_the_code = worn()
    assert len(in_the_code) >= 18, "the search in the C++ code found too few bodies to prove anything"
    missing = {name: path for name, paths in in_the_code.items() for path in paths - bodies if not path.startswith(write_rest_poses.FORBIDDEN)}
    assert not missing


def test_every_body_it_reads_is_one_the_game_wears():
    in_the_code = set().union(*worn().values())
    assert {path for path, _ in write_rest_poses.BODIES.values()} <= in_the_code


def test_no_forbidden_pack_is_opened():
    for body, movements in write_rest_poses.BODIES.values():
        for path in (body, movements or ""):
            assert not (path + "/").startswith(write_rest_poses.FORBIDDEN)
