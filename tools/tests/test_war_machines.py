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
    #: How deep a machine may reach into the floor. These five are sunk in it or driven through it.
    deep = {"Mine": 30, "TrapLid": 30, "StakePlate": 24, "StandingSword": 20, "TripMine": 14}
    assert -deep.get(name, 12) <= spread(made[name])[0][2] <= 0.5


def test_the_fifteen_later_ones_are_as_large_as_the_page_says(made):
    def size(name, part):
        low, high = made[name][part][0].size()
        return np.array(high) - low, np.array(high)

    assert 36 <= size("BoltTurret", "head")[1][2] <= 58, "the turret is knee-high"
    assert 85 <= size("SpikePost", "post")[1][2] <= 110, "the spike post is hip-high"
    assert size("StakePlate", "plate")[1][2] < 12, "only the points of the stakes show"
    assert size("Mine", "lid")[1][2] < 8, "only the lid of the mine shows"
    assert 290 <= made["GutWire"]["peg2"][1][1] - made["GutWire"]["peg1"][1][1] <= 310, "the wire is 3 m long, twice the distance that sets it off"
    assert size("BoltTrap", "table")[1][2] < 22, "the turntable is knee-low"
    assert 180 <= np.abs(np.array(made["StandingSword"]["splinters"][0].size())[:, :2]).max() <= 215, "the splinters fill the 2 m that make enemies bleed"
    low, high = spread(made["ShieldWall"])
    assert 385 <= high[1] - low[1] <= 410 and 115 <= high[2] <= 140, "the wall is 4 m wide and chest-high"
    bent = made["ShieldWallRound"]
    boards = np.vstack([corners for name, (pile, _) in bent.items() if name != "shield" for corners in pile.corners])
    far = np.linalg.norm(boards[:, :2], axis=1)
    assert 238 <= far.min() and far.max() <= 265, "8 m round the caster: a radius of 254.6 cm, and the panels are straight"
    assert -8 <= boards[:, 0].min() <= 4 and boards[:, 2].max() <= 140, "half a circle, open behind"
    assert 640 <= np.linalg.norm(np.vstack(made["WhipPost"]["lash"][0].corners)[:, :2], axis=1).max() <= 725, "the lash reaches the 7 m it strikes"


def test_there_are_twenty_of_them_and_the_bent_wall():
    assert len(war_machines.MACHINES) == 21 and set(war_machines.MOST) == set(war_machines.MACHINES)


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


def test_every_part_that_opens_or_moves_exists_and_opens_in_half_a_second():
    import war_machine_places as places

    told = places.places()
    assert set(told) == set(places.CLOSED) == set(places.FOR) == set(war_machines.MACHINES)
    for name, machine in told.items():
        parts = set(machine["parts"])
        assert set(places.CLOSED[name]) <= parts and set(places.DOES.get(name, {})) <= parts, name
        assert len(parts) <= (7 if name == "ShieldWallRound" else 6), "six parts at most for one body, and seven for the half circle alone"
        for part in machine["parts"].values():
            if part["opens"]:
                assert part["opens"]["starts"] + part["opens"]["lasts"] <= 0.5 + 1e-9, name
