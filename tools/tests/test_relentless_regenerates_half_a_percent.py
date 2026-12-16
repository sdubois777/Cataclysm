"""Relentless regenerates 0.5% of a creature's maximum health a second, as the project owner chose on 2026-12-16.

WHY. At 2% the owner's gatekeeper (24,247 health) regenerated 485 a second against the 440 the owner dealt, and could
not be killed. A creature regenerating a share r of its maximum H dies only to more than r x H a second. The owner
chose 0.5%, continuous, with no pause and no exception, from four options; `docs/DECISIONS.md`, 2026-12-16.

WHAT IS HELD, on three sides that must agree:

- the engine's rate, `RelentlessHealthPerSecondShare` in `CataclysmEnemyModifiers.h`, is 0.005;
- the sentence a player reads, `game/Data/EnemyModifiers.csv`'s `Generic_Relentless` description, states 0.5% and no
  delay after damage;
- the boss's `RELENTLESS:` log line prints the share to one decimal place, without which 0.5% prints as 0% or 1%.

The Unreal tests `Cataclysm.EnemyModifiers.ARelentlessCreatureRestoresHalfAPercentOfItsMaximumEachSecond` and
`Cataclysm.BossHealthLog.ARelentlessBossSaysWhatItsRegenerationRestoredInEachWindow` check the same rate in play.
"""

from __future__ import annotations

import csv
import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"
MODIFIERS_HEADER = SOURCE / "Character" / "CataclysmEnemyModifiers.h"
ENEMY_CHARACTER = SOURCE / "Character" / "CataclysmEnemyCharacter.cpp"
ENEMY_MODIFIERS_CSV = REPO_ROOT / "game" / "Data" / "EnemyModifiers.csv"

#: The owner's choice, as a share of maximum health a second.
OWNERS_SHARE = 0.005


def test_the_engine_regenerates_the_owners_share():
    text = MODIFIERS_HEADER.read_text(encoding="utf-8")
    found = re.findall(r"static constexpr float RelentlessHealthPerSecondShare = ([0-9.]+)f;", text)
    assert found == ["0.005"], found
    assert float(found[0]) == OWNERS_SHARE


def test_the_description_states_the_rate_and_no_delay():
    with ENEMY_MODIFIERS_CSV.open(encoding="utf-8-sig", newline="") as handle:
        rows = {row["Name"]: row for row in csv.DictReader(handle)}
    description = rows["Generic_Relentless"]["Description"]
    assert description == "Regenerates 0.5% of its maximum health every second, which no other creature does."
    assert "unless damaged" not in description.lower()


def test_the_log_line_prints_the_share_to_one_decimal_place():
    text = ENEMY_CHARACTER.read_text(encoding="utf-8")
    # TO THE END OF THE FORMAT, `."),`, and not to the first semicolon: the format's own text holds one ("a second;").
    start = text.index('TEXT("RELENTLESS: %s regenerated')
    line = text[start:text.index('."),', start)]
    assert "%.1f%% of its maximum health a second" in line, line
    assert "%.0f%% of its maximum" not in line, line
