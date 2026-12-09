"""How much stronger the tier 8 reference character gets if enchantments are added on top of 4 affixes, against
today's shape, where each enchantment takes an affix's place.

Run from `sim/`:  python analyse_enchantment_slots.py

The model is `cataclysm_sim/enchantment_power.py`; every judgement it makes is stated there. This prints:

1. the share of drawn benefits and drawbacks in each class, the uncounted (ZERO) class first;
2. the figures at 0, the expected tier 8 count, 18, 36, 54 and 72 enchantments, for the owner's shape and today's
   (proportional removal, and weakest-first beside it), counting the modelled rows only;
3. the same, "if the unmodelled rows matched the modelled ones";
4. the owner's shape with every uptime at 0 and at 1;
5. how the result would move as skill rows are added, an estimate;
6. what the decision rule says.
"""
from __future__ import annotations

from cataclysm_sim import enchantment_power as ep

#: The 5% line on damage per hit is the stated tolerance of the creature health fit. The same line on effective
#: health is a JUDGEMENT, accepted by the coordinating session on 2026-12-09.
ALARM = 0.05

#: The planned skill pool (`docs/Skill_Enchantments.md`, "Summary"): rows by sheet weight 1 to 4 across all three
#: Cataclysms, used only to spread hypothetical rows over the bands.
PLANNED_BAND_MIX = {1: 151, 2: 421, 3: 445, 4: 79}


def _skill_mass(favoured_rows: float, other_rows: float) -> dict[str, dict[int, float]]:
    """Hypothetical skill rows, by slot and band, as weight: favoured rows weigh 4 on a weapon and a ring; other rows
    weigh 1/32 on a ring and nothing on a weapon."""
    total = sum(PLANNED_BAND_MIX.values())
    mix = {b: n / total for b, n in PLANNED_BAND_MIX.items()}
    return {
        "Weapon": {b: favoured_rows * ep.FAVOURED_SKILL_WEIGHT * m for b, m in mix.items()},
        "Ring": {b: (favoured_rows * ep.FAVOURED_SKILL_WEIGHT + other_rows * ep.UNHELD_SKILL_WEIGHT) * m
                 for b, m in mix.items()},
    }


def _line(label: str, figures: ep.Figures, zero: float) -> str:
    return (f"  ZERO {zero:5.1%} | {label:<26} hit {figures.damage_per_hit_ratio:6.3f}  "
            f"avg {figures.average_hit_ratio:6.3f}  dps {figures.damage_per_second_ratio:6.3f}  "
            f"eff.health {figures.effective_health_ratio:6.3f}  "
            f"Gatekeeper {figures.whole_hits['Gatekeeper']:>2} ({figures.hits['Gatekeeper']:5.2f})  "
            f"Imp {figures.whole_hits['Imp']:>3} ({figures.hits['Imp']:6.1f})")


def _table(title: str, counts: list[tuple[str, float]], zero: float, uptimes: ep.Uptimes, matched: bool) -> dict:
    print(f"\n{title}")
    out = {}
    for label, n in counts:
        added = ep.expected_enchantments(n, uptimes, matched=matched)
        new = ep.measure(added)
        today = ep.measure(added, ep.proportional_removal(n))
        weakest = ep.measure(added, ep.weakest_first_removal(n))
        print(f" N = {label}")
        print(_line("owner: 4 affixes + N", new, zero))
        print(_line("today, proportional", today, zero))
        print(_line("today, weakest first", weakest, zero))
        out[label] = new
    return out


def main() -> None:
    shares = ep.shares()
    zero = shares.get("benefit zero", 0.0)
    expected = ep.expected_count_at(ep.TIER)
    counts = [("0", 0.0), (f"{expected:.2f} (expected, tier 8 drop odds)", expected), ("18", 18.0), ("36", 36.0),
              ("54", 54.0), ("72 (the ceiling)", 72.0)]

    print("WHAT IS AND IS NOT COUNTED, as shares of draws over the 18 pieces")
    for side in ("benefit", "drawback"):
        parts = "  ".join(f"{c} {shares.get(f'{side} {c}', 0.0):5.1%}" for c in ("zero", "exact", "scoped", "uptime",
                                                                                 "set"))
        print(f"  {side:<8}  {parts}")
    print(f"  skill or aura rows among benefits: {shares.get('benefit skill rows', 0.0):.2%}")
    print(f"  Expected enchantments at tier {ep.TIER} from the drop odds: {expected:.3f} across 18 pieces"
          " (a judgement, and a low one: a player keeps the best piece found)")
    print("  Ratios are of the character with no enchantments. 'avg' includes criticals; 'dps' adds attack speed.")
    print("  eff.health is the creature (Gatekeeper or Imp) whose hits-to-kill moved most.")

    lean = ("LEANS LOW: more of the drawbacks than of the benefits are counted"
            if shares.get("drawback zero", 0.0) < zero else "does not lean low: the benefits are counted as fully as"
            " the drawbacks")
    _table(f"MODELLED ROWS ONLY, stated uptimes. This {lean}.", counts, zero, ep.STATED, matched=False)
    matched = _table("IF THE UNMODELLED ROWS MATCHED THE MODELLED ONES, stated uptimes.", counts, zero, ep.STATED,
                     matched=True)

    print("\nUPTIME SENSITIVITY, owner's shape, modelled rows only and matched")
    for label, uptimes in (("every uptime 0", ep.NEVER), ("stated uptimes", ep.STATED), ("every uptime 1", ep.ALWAYS)):
        for m in (False, True):
            for name, n in (("expected", expected), ("72", 72.0)):
                fig = ep.measure(ep.expected_enchantments(n, uptimes, matched=m))
                print(_line(f"{label}, {'matched' if m else 'modelled'}, N={name}", fig, zero))

    print("\nSKILL ROWS, AN ESTIMATE. Each added row is counted as worth nothing to the measured basic attack, because a"
          " skill row names another slot.")
    for label, favoured, other in (("today's pool", 0.0, 0.0),
                                   ("+83 data-only rows (2 favour a Demonic Greatsword)", 2.0, 81.0),
                                   ("all 1096 planned (41 favour it)", 41.0, 1055.0)):
        mass = _skill_mass(favoured, other)
        grown = ep.shares(mass)
        skill = grown.get("benefit skill rows", 0.0)
        line = []
        for name, n in (("expected", expected), ("72", 72.0)):
            fig = ep.measure(ep.expected_enchantments(n, matched=True, extra_skill_mass=mass))
            line.append(f"N={name}: hit {fig.damage_per_hit_ratio:.3f} eff.health {fig.effective_health_ratio:.3f}")
        # The ZERO share of this grown pool, which the added rows raise, first as on every other result line.
        print(f"  ZERO {grown.get('benefit zero', 0.0):5.1%} | {label:<52} skill share of benefits {skill:5.1%}   "
              + "   ".join(line))

    print("\nDECISION RULE: over 5% on damage per hit or effective health at the expected count means a question to"
          " the owner.")
    at = matched[counts[1][0]]
    moved = max(abs(at.damage_per_hit_ratio - 1.0), abs(at.effective_health_ratio - 1.0))
    print(f"  At the expected count ({expected:.2f}), matched estimate: largest move {moved:.2%}"
          f" -> {'OVER' if moved > ALARM else 'under'} the line.")
    if expected < 1.0:
        print("  The expected count is under one enchantment across 18 pieces, so this verdict says little; the rows"
              " at 18 to 72 are the ones that decide what a geared player meets.")


# Called at import rather than behind `if __name__ == "__main__"`, as `analyse_explorer_rate.py` does, because
# `tests/test_analysis_scripts.py` runs every script with `runpy.run_path` and no run name.
main()
