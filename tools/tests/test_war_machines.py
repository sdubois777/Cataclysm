"""War's machines keep to the limits that `docs/Skill_Looks.md` and the work order set: light, of the right size, whole, and never two alike."""

import pathlib
import sys

import pytest

np = pytest.importorskip("numpy")
pytest.importorskip("PIL")
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "models"))

import war_machines  # noqa: E402
import war_surfaces  # noqa: E402
from war_parts import Pile  # noqa: E402


@pytest.fixture(scope="module")
def made():
    return {name: make() for name, make in war_machines.MACHINES.items()}


def spread(parts):
    return np.min([p.size()[0] for p, _ in parts.values()], 0), np.max([p.size()[1] for p, _ in parts.values()], 0)


@pytest.mark.parametrize("name", war_machines.MACHINES)
def test_a_machine_is_light_enough_for_twelve_to_stand_at_once(made, name):
    assert sum(p.triangles() for p, _ in made[name].values()) <= war_machines.MOST[name]


def test_the_machines_are_as_large_as_the_approved_page_says(made):
    low, high = spread(made["Ballista"])
    assert 100 <= high[1] - low[1] <= 140, "the ballista is as wide as two men"
    low, high = (np.array(a) for a in made["Ballista"]["bolt"][0].size())
    assert 160 <= high[0] - low[0] <= 190, "its bolt is as long as a man"
    assert spread(made["Banner"])[1][2] > 200, "the banner stands taller than the player"
    assert 45 <= made["Gadget"]["frame"][0].size()[1][2] <= 60, "the frame is knee-high"
    low, high = made["BladeTrap"]["wheel"][0].size()
    assert 70 <= high[0] - low[0] <= 95, "the trap's wheel is as wide as a shield"
    assert high[2] < 15, "and lies flat"


@pytest.mark.parametrize("name", war_machines.MACHINES)
def test_every_machine_stands_on_the_floor(made, name):
    assert -12 <= spread(made[name])[0][2] <= 0.5


def test_every_face_finds_its_surface_in_the_pictures(made):
    """A face whose corners lie in two strips would show wood and iron smeared into each other."""
    strips = np.array(sorted(war_surfaces.STRIPS.values()))
    for name, parts in made.items():
        for part, (pile, _) in parts.items():
            _, faces, places, colours = pile.done()
            assert len(faces) == len(places) == len(colours)
            for face, place, colour in zip(faces, places, colours, strict=True):
                assert len(face) == len(place) == len(colour)
                first = np.searchsorted(strips[:, 0], place[:, 1].min() + 1e-6) - 1
                assert place[:, 1].max() <= strips[first, 1], f"{name} {part}: a face runs from {strips[first]} into the next surface"


def test_the_strips_fill_the_picture_without_overlap():
    strips = sorted(war_surfaces.STRIPS.values())
    assert strips[0][0] == 0 and strips[-1][1] == 1
    assert all(a[1] == b[0] for a, b in zip(strips, strips[1:], strict=False))


def outward(pile):
    """The space the skin encloses, positive when its faces look outward."""
    corners, faces, _, _ = pile.done()
    return sum(np.dot(corners[f[0]], np.cross(corners[f[k]], corners[f[k + 1]])) for f in faces for k in range(1, len(f) - 1)) / 6


def test_the_faces_of_every_kind_of_part_look_outward():
    makes = {
        "beam": lambda p: p.beam([(0, 0, 0), (60, 10, 20)], 10, 12),
        "turned": lambda p: p.turned((0, 0, 0), (0, 0, 1), [(0, 8), (10, 9), (20, 5)]),
        "hoop": lambda p: p.hoop((0, 0, 5), (0, 0, 1), 30, 4, 3),
        "rope": lambda p: p.rope([(0, 0, 0), (20, 5, 0), (30, 20, 5)]),
        "link": lambda p: p.chain([(0, 0, 0), (30, 0, 0)]),
        "blade": lambda p: p.blade([(0, 0, 0), (30, 4, 0), (60, 20, 0)], (5, 6, 1)),
        "two-edged blade": lambda p: p.blade([(0, 0, 0), (60, 0, 0)], (5, 1), both=True),
        "clod": lambda p: p.clod((0, 0, 0), 6),
    }
    for name, make in makes.items():
        pile = Pile(1)
        make(pile)
        assert outward(pile) > 0, name


def test_no_two_parts_of_one_kind_are_alike():
    pile = Pile(3)
    for _ in range(2):
        pile.beam([(0, 0, 0), (50, 0, 0)], 10, 10)
    one, two = pile.corners
    assert np.abs(one - two).max() > 0.2
    assert pile.colours[0][0][2] != pile.colours[-1][0][2]


def test_the_same_seed_makes_the_same_machine(made):
    again = war_machines.MACHINES["KnifePot"]()
    for part, (pile, _) in again.items():
        assert np.array_equal(pile.done()[0], made["KnifePot"][part][0].done()[0])
