"""How much stronger the tier 8 reference character gets if enchantments are added on top of 4 affixes, against
today's shape, where each enchantment takes an affix's place.

Run from `sim/`:  python analyse_enchantment_slots.py

The model is `cataclysm_sim/enchantment_power.py`; every judgement it makes is stated there.

EVERY FIGURE IS A MULTIPLE OF THE BARE CHARACTER: the reference build with its 59 affixes and no enchantment. "hit
x0.540" means damage per non-critical hit is 0.540 times the bare character's, 46% lower, not a 0.54% change.

It prints:

1. the share of drawn benefits and drawbacks in each class, the uncounted (ZERO) class first;
2. the random-draw figures at 18 and 72 enchantments (the counts the coordinating session ruled decide), with the
   tier 8 drop-odds count as context, for the owner's shape and today's, counting the modelled rows only and then "if
   the unmodelled rows matched the modelled ones";
3. the owner's shape with every uptime at 0 and at 1;
4. SELECTION, a judgement about player behaviour: a careful player keeps a pair only if it does not lower the
   product of the two figures;
5. what the random-draw result says about the pool;
6. how the result would move as skill rows are added, an estimate;
7. what the decision rule says.
"""
from __future__ import annotations

from cataclysm_sim import enchantment_power as ep
from cataclysm_sim import loot

#: The 5% line on damage per hit is the stated tolerance of the creature health fit. The same line on effective
#: health is a JUDGEMENT, accepted by the coordinating session on 2026-12-09.
ALARM = 0.05

#: The counts that decide, ruled by the coordinating session on 2026-12-09: one enchantment per piece, and the
#: ceiling of four per piece.
DECIDING = (18.0, 72.0)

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
    return (f"  ZERO {zero:5.1%} | {label:<34} hit x{figures.damage_per_hit_ratio:5.3f}  "
            f"avg x{figures.average_hit_ratio:5.3f}  dps x{figures.damage_per_second_ratio:5.3f}  "
            f"eff.health x{figures.effective_health_ratio:5.3f}  "
            f"Gatekeeper {figures.whole_hits['Gatekeeper']:>2} ({figures.hits['Gatekeeper']:5.2f})  "
            f"Imp {figures.whole_hits['Imp']:>3} ({figures.hits['Imp']:6.1f})")


def moved(figures: ep.Figures) -> float:
    """The larger of the two moves the decision rule reads: damage per hit and effective health."""
    return max(abs(figures.damage_per_hit_ratio - 1.0), abs(figures.effective_health_ratio - 1.0))


def _table(title: str, counts: list[tuple[str, float]], zero: float, matched: bool) -> dict[str, dict[float, ep.Figures]]:
    print(f"\n{title}")
    out: dict[str, dict[float, ep.Figures]] = {"owner": {}, "today proportional": {}, "today weakest first": {}}
    for label, n in counts:
        added = ep.expected_enchantments(n, ep.STATED, matched=matched)
        print(f" N = {label}")
        for name, removed in (("owner", {}), ("today proportional", ep.proportional_removal(n)),
                              ("today weakest first", ep.weakest_first_removal(n))):
            fig = ep.measure(added, removed)
            out[name][n] = fig
            print(_line(name, fig, zero))
    return out


def main() -> dict[str, dict[float, ep.Figures]]:
    shares = ep.shares()
    zero = shares.get("benefit zero", 0.0)
    expected = ep.expected_count_at(ep.TIER)
    counts = [(f"{expected:.2f} (context only: tier 8 drop odds)", expected), ("18 (one per piece, DECIDES)", 18.0),
              ("72 (the ceiling, DECIDES)", 72.0)]

    print("EVERY FIGURE IS A MULTIPLE OF THE BARE CHARACTER (the reference build, 59 affixes, no enchantment).")
    print("  'hit x0.540' is 0.540 times the bare character's damage per hit: 46% lower. 'avg' includes criticals;")
    print("  'dps' adds attack speed; eff.health is for the creature (Gatekeeper or Imp) whose hits-to-kill moved most.")
    print("\nWHAT IS AND IS NOT COUNTED, as shares of draws over the 18 pieces")
    for side in ("benefit", "drawback"):
        parts = "  ".join(f"{c} {shares.get(f'{side} {c}', 0.0):5.1%}"
                          for c in ("zero", "exact", "scoped", "uptime", "set"))
        print(f"  {side:<8}  {parts}")
    print(f"  skill or aura rows among benefits: {shares.get('benefit skill rows', 0.0):.2%}")
    odds = loot.rarity_distribution(ep.TIER)
    enchanted = ", ".join(f"{r} {odds.get(r, 0.0):.3%}" for r in ("Legendary", "Mythical", "Ascendant", "Cataclysmic"))
    print(f"  CONTEXT: at tier {ep.TIER} drop odds a piece is {enchanted}, so a set of 18 average drops carries"
          f" {expected:.3f} enchantments.")
    print("  That says how rare an enchanted drop is at tier 8, not what a farmed character holds.")

    lean = ("LEANS LOW: more of the drawbacks than of the benefits are counted"
            if shares.get("drawback zero", 0.0) < zero else "does not lean low: the benefits are counted as fully as"
            " the drawbacks")
    results: dict[str, dict[float, ep.Figures]] = {}
    for name, table in _table(f"RANDOM DRAW, MODELLED ROWS ONLY, stated uptimes. This {lean}.", counts, zero,
                              matched=False).items():
        results[f"random, modelled, {name}"] = table
    for name, table in _table("RANDOM DRAW, IF THE UNMODELLED ROWS MATCHED THE MODELLED ONES, stated uptimes.",
                              counts, zero, matched=True).items():
        results[f"random, matched, {name}"] = table

    print("\nUPTIME SENSITIVITY, random draw, owner's shape")
    for label, uptimes in (("every uptime 0", ep.NEVER), ("stated uptimes", ep.STATED), ("every uptime 1", ep.ALWAYS)):
        for m in (False, True):
            for n in DECIDING:
                fig = ep.measure(ep.expected_enchantments(n, uptimes, matched=m))
                print(_line(f"{label}, {'matched' if m else 'modelled'}, N={n:.0f}", fig, zero))

    print("\nSELECTION: A JUDGEMENT ABOUT PLAYER BEHAVIOUR. A pair is kept only if it does not lower the product of the"
          " two figures;")
    print("  otherwise the place stays empty (owner's shape) or keeps its affix (today's). Each pair is judged on the"
          " bare character,")
    print("  modelled rows at the stated uptimes, and the kept pairs count their MODELLED rows only. A pair with both"
          " halves uncounted")
    print("  is kept in the owner's shape at no measured change, and rejected in today's, where it would cost an affix."
          " A pair with an")
    print("  uncounted benefit and a counted drawback is rejected. Today's shape displaces an average affix. Sets are"
          " never kept.")
    for shape, name in ((ep.OWNER, "owner's shape, into an empty place"), (ep.TODAY, "today's shape, over an affix")):
        place = ep.selected_place("Chest", shape)
        print(f"  {name}: {place.keep_share:.1%} of drawn pairs kept, {place.kept_unmeasured:.1%} of draws kept at no"
              " measured change")
    results["selected, owner"] = {}
    results["selected, today"] = {}
    for n in DECIDING:
        for shape, name in ((ep.OWNER, "owner: 4 affixes + kept"), (ep.TODAY, "today: kept replace affixes")):
            added, removed, keep = ep.selected_enchantments(n, shape)
            fig = ep.measure(added, removed)
            results[f"selected, {shape}"][n] = fig
            print(_line(f"{name}, N={n:.0f}", fig, zero) + f"  places kept {keep:.1%}")

    print("\nWHAT THE RANDOM-DRAW RESULT SAYS ABOUT THE POOL")
    written = ep.damage_kind_shares(reaching=False)
    print(f"  As written, every attack damage row: drawn benefits {written.get('benefit increased', 0.0):.1%}"
          f" 'increased', {written.get('benefit more', 0.0):.1%} 'more', {written.get('benefit flat', 0.0):.1%} flat;"
          f" drawn drawbacks {written.get('drawback more', 0.0):.1%} 'less',"
          f" {written.get('drawback increased', 0.0):.1%} 'reduced'.")
    print("  Counting only the rows that reach the measured basic attack (no tag it lacks, no unmodelled condition):")
    kinds = ep.damage_kind_shares()
    bonus = ep.measure({("attack_damage", "increased"): 0.10}).damage_per_hit_ratio
    malus = ep.measure({("attack_damage", "more"): -0.10}).damage_per_hit_ratio
    print(f"  drawn benefits {kinds.get('benefit increased', 0.0):.1%} as"
          f" 'increased', {kinds.get('benefit more', 0.0):.1%} as 'more'.")
    print(f"  drawn drawbacks {kinds.get('drawback more', 0.0):.1%} as 'less' (the more bucket),"
          f" {kinds.get('drawback increased', 0.0):.1%} as 'reduced' (the increased bucket).")
    print(f"  On the bare character, +10% increased damage gives hit x{bonus:.3f}, and 10% less damage gives"
          f" hit x{malus:.3f}.")
    print("  So the damage benefits are mostly written into the bucket the character already fills, and the damage")
    print("  drawbacks into the bucket it does not, and an average drawn pair costs damage.")

    print("\nSKILL ROWS, AN ESTIMATE. Each added row is counted as worth nothing to the measured basic attack, because a"
          " skill row names another slot.")
    for label, favoured, other in (("today's pool", 0.0, 0.0),
                                   ("+83 data-only rows (2 favour a Demonic Greatsword)", 2.0, 81.0),
                                   ("all 1096 planned (41 favour it)", 41.0, 1055.0)):
        mass = _skill_mass(favoured, other)
        grown = ep.shares(mass)
        skill = grown.get("benefit skill rows", 0.0)
        parts = []
        for n in DECIDING:
            fig = ep.measure(ep.expected_enchantments(n, matched=True, extra_skill_mass=mass))
            parts.append(f"N={n:.0f}: hit x{fig.damage_per_hit_ratio:.3f} eff.health x{fig.effective_health_ratio:.3f}")
        # The ZERO share of this grown pool, which the added rows raise, first as on every other result line.
        print(f"  ZERO {grown.get('benefit zero', 0.0):5.1%} | {label:<52} skill share of benefits {skill:5.1%}   "
              + "   ".join(parts))

    print("\nDECISION RULE: a move of more than 5% on damage per hit or effective health, at 18 or at 72 enchantments,"
          " means a question to the owner.")
    for name, table in results.items():
        for n in DECIDING:
            m = moved(table[n])
            print(f"  {name:<40} N={n:<3.0f} largest move {m:6.2%} -> {'OVER' if m > ALARM else 'under'} the line.")
    return results


# Called at import rather than behind `if __name__ == "__main__"`, as `analyse_explorer_rate.py` does, because
# `tests/test_analysis_scripts.py` runs every script with `runpy.run_path` and no run name.
RESULTS = main()
