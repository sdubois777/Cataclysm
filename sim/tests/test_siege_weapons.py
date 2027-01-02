"""The siege weapons of War's Quest dungeon last as long at every tier, and their shots cost what was asked."""
from __future__ import annotations

import pytest
from cataclysm_sim import siege


@pytest.mark.parametrize("tier", range(1, 9))
def test_a_weapon_lasts_eight_to_ten_seconds(tier: int) -> None:
    least, most = siege.SECONDS_ASKED
    for floor in siege.WEAPON_FLOORS:
        assert least <= siege.seconds_to_destroy(tier, floor) <= most, (tier, floor)


@pytest.mark.parametrize("tier", range(1, 9))
def test_one_shot_in_four_costs_at_most_a_hundredth_of_the_life_a_second(tier: int) -> None:
    for ring in siege.RINGS:
        for twice in siege.SHOTS:
            for floor in siege.WEAPON_FLOORS:
                cost = siege.life_a_second(tier, floor, siege.four_weapons(twice), ring)
                assert 0.0 < cost <= siege.MOST_LIFE_A_SECOND, (tier, ring, twice.weapon, floor)


def test_the_last_weapon_keeps_its_own_pause() -> None:
    bombard, _, trebuchet = siege.SHOTS
    assert siege.seconds_for_a_round((bombard,)) == pytest.approx(7.3)
    assert siege.seconds_for_a_round((trebuchet,)) == pytest.approx(12.2)
    # FOUR WEAPONS: one shot at a time takes less than the trebuchet's own pause.
    assert siege.seconds_for_a_round(siege.four_weapons(bombard)) == pytest.approx(12.2)
