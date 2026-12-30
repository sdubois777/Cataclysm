"""Every place that asks for a stat is listed here, with what it hands over.

WHY THIS EXISTS. Issue #1992. `UCataclysmAbilitySystemComponent::StatForSkill`
takes the state a condition may read as POSITIONAL PARAMETERS WITH DEFAULTS --
the target is the ninth, the distance to it the seventh, whether it is staggered
the eighth. A call that stops early supplies nothing for the rest, **and nothing
at that call site is written down to be wrong.** The condition then reads a field
nobody filled, answers false every time, and the row grants nothing, with no
error anywhere. That has happened three times: issues #1973, #1981 and #1982.

WHAT THIS DOES NOT DO, AND CANNOT. It does not find the faults. Measured on
af715829: of the 61 call sites, 54 pass three arguments and supply no state
at all -- and nearly all of those are CORRECT, because there is no blow, no
target and no skill in hand at a regeneration tick or a resource generator.
Fifteen are in `CataclysmFervour.cpp` alone. A check that flagged every short
call would report dozens of problems, be wrong about almost all of them, and be
switched off.

SO IT MAKES THE DECISION VISIBLE INSTEAD. `INVENTORY` records every call site
and what it hands over, each with one short reason, so that a three-argument call
in a regeneration tick is recorded as CORRECT rather than merely tolerated. A new
call site, a changed one, or one that has gone all fail it, which forces whoever
adds or edits a lookup to write down what state it passes.

AND ONE THING IS ASSERTED OUTRIGHT. A call that hands over a target must hand
over the distance and the stagger too, or be listed by name in
`TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER` with the reason. That is issue
#1992's own finding. It caught the change made for #1982, which passed a target
and left both at their defaults; those two lookups were that list's only entries,
and the list emptied when #1992 handed them the distance and the stagger.

HOW IT READS THE SOURCE, said here because a check should report its own scope.
Comments and string literals are blanked first, so a name in prose or inside
`TEXT("...")` is never counted; the definition of the function itself is skipped;
arguments are split by MATCHING PARENTHESES rather than on commas, because
`FCataclysmBlowContext()` and `AbilitySystem->GetNumericAttribute(Speed)` hold
commas and brackets of their own. Only `game/Source` is read, and anything under
a `Tests` directory is excluded.

THE KEY IS THE FILE AND THE WHOLE ARGUMENT LIST. Not the line number, which goes
stale on any edit above it; not the stat name, because 11 of the 61 name
their stat literally and the rest pass a variable. Measured: the whole argument
list gives 61 distinct keys for 61 calls, with none colliding, where the file
and the first argument alone collide on two calls in `CataclysmRegeneration.cpp`.

THE LINES HERE ARE LONG ON PURPOSE. An argument list is data rather than prose,
and splitting one across fragments would bury a real change in reflowing. This
project does not enforce a line length; `pyproject.toml` selects `E9`, `F` and
`B` only, and says why.
"""

from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE_ROOT = REPO_ROOT / "game" / "Source"

#: The commit the counts below were measured on. A count is a measurement of a
#: tree rather than a property of the design, so it is labelled with the tree.
MEASURED_AT = "af715829da8789c5f29f19413255d13b0f42f703"

#: How many call sites that commit held. THE INVENTORY BELOW HOLDS 69, counted
#: with `len(INVENTORY)` on 2026-09-23 on branch `feat/zone-first-sweep`,
#: and the extra are dated rather than folded into the figure above. Among
#: them: issue #2000 replaced a rate lookup here with an asked-for reduction,
#: the Behind the Veil keystone added one of its own, issue #1815's live
#: maximum health added one, and issue #1686's non-critical share, projectile
#: later-hit share and zone first-sweep share one each. THIS
#: SENTENCE SAID 64 WHILE THE LIST HELD 66: a count carried forward by adding
#: one keeps an earlier miscount. A count describes a tree, so the label
#: stays with the tree it was taken on and the movement is written out.
#: Issue #1833 group C part 3a added one more on 2026-09-30, the share of
#: armour a critical strike ignores; part 3b one more, a share of the
#: maximum mana added to a skill's cost.
#: Issue #1833 group E part 3 added one more on 2026-10-02, the wearer's armour
#: an armour nova strikes with.
#: Issue #1833 group E part 4a added three more on 2026-10-02, the two reaches
#: and the More damage `UCataclysmSharedBuffs::Step` gives allies.
#: Part 4b added two more: the seconds a necrosis-risen imp lasts and the wait
#: before a lost minion is summoned again.
#: Part 4c added one more: the flag that shares an aura's immunities with allies.
#: Damage over time on the wearer by ailment added one more on 2026-10-06, the
#: flag by which a target refuses an ailment, and changed what two existing
#: lookups hand over: the defender's stats and the duration of an effect on a
#: character are now asked with the tags of what arrives.
#: Absorbed damage stored added two more on 2026-10-07, the caps of the two
#: stores, each asked where its store fills and where it is spent.
#: The class resource generation rate added one more on 2026-10-07, asked by
#: the one helper every gain of class resource goes through.
#: Overheal becoming a temporary absorb added one more on 2026-10-07, the cap
#: of what overheal may fill, asked where a heal of health did not all fit.
#: The four one-site stats of 2026-10-07 added three more: how fast a payment
#: of leech arrives, the least width of a strike's arc, and the seconds a
#: staggered enemy is rooted. The fourth, the energy shield's own damage taken,
#: is asked through `DefenderStat`, whose one call was already here.
#: Four things a worn row makes a movement skill do added one more on
#: 2026-10-07: one helper on the movement skill asks all four stats.
#: The crowd control health ceiling added one more on 2026-10-07, asked of
#: the applier where a stun, a knockdown, a fear or a displacement is applied.
#: Ricochet and pierce from a worn row added two more on 2026-10-07, the
#: bounces a row adds to a projectile skill and the flag by which it pierces
#: all, each asked by one helper of `UCataclysmProjectileSkill`.
#: The flag by which a worn row forbids walking added one more on 2026-10-08,
#: asked by the one helper the player controller's refusal of a step calls.
#: The flag by which a landed hit cuts short a running skill added one more on
#: 2026-10-08, asked in `NoteHitTaken` with each running skill's tags.
#: The seconds a worn row adds to a skill's wind-up added one more on
#: 2026-10-08, asked in `SecondsUntilTheSwingConnects` with the skill's tags.
#: The share of its summoner's armour and resistances a minion takes added one
#: more on 2026-10-08, asked of the summoner in `InheritedDefencesOf` with the
#: minion's own type tags, once for each blow a minion takes.
#: A charge's blow being told how far the charge went added NONE on
#: 2026-10-08 and changed what one existing lookup hands over: the spell
#: damage lookup now passes the metres charged and the range the skill used,
#: the eleventh and twelfth arguments, so its key here changed with it.
#: How much faster a cooldown recovers added one more on 2026-10-09, asked in
#: `CooldownAfterReduction` with the skill's tags beside the reduction and the
#: lengthening, for the dungeon rule Fragmented Reality.
#: The flag by which the dungeon rule Suffering Aura takes no mana from its
#: holder added one more on 2026-10-10, asked by the one helper the condition
#: on that rule's mana loss calls.
#: An immunity to the damage type that hit added two more on 2026-10-12, the
#: chance and the seconds, both asked by `RollDamageTypeImmunityOnHit` once a
#: typed hit on its wearer has been taken.
#: The flag by which retaliation cannot be mitigated added one more on
#: 2026-10-12, asked by `UCataclysmRetaliation::CannotBeMitigatedFor` where a
#: payment of retaliation is built.
#: The seconds after which an enemy is immune to its attacker added one more
#: on 2026-10-12, asked of the attacker by `IsImmuneToDamageOf` where a blow
#: on that enemy is resolved.
#: The projectiles a row adds to a projectile skill's one added one more on
#: 2026-10-12, asked by `UCataclysmProjectileSkill::ExtraProjectilesWithRows`
#: where the skill fires.
#: A share of damage taken dealt over seconds added two more on 2026-10-12,
#: the share and the seconds, both asked of the struck character by
#: `UCataclysmDelayedDamage::DelayShare` where a blow's damage reaches health.
#: Since 2026-10-13 the same two lookups are made by
#: `UCataclysmDelayedDamage::ShareThatWouldBeDelayed`, which `DelayShare`
#: calls and which the two saves from a lethal blow also ask. They moved and
#: none was added, so the count did not change.
#: A debuff of the wearer's cutting what its carrier deals added two more on
#: 2026-10-13, both asked by `UCataclysmDebuffs::NoteLaid` where a debuff is
#: put on another character: the cut, and the Conduit flag for what a zone lays.
#: A wearer immune to debuffs that lays none added one more on 2026-10-13,
#: asked by `UCataclysmDebuffs::HoldsImmuneAndAppliesNone`.
#: The chance that a damage over time ailment explodes when it ends by time
#: added one more on 2026-10-13, asked of the applier in
#: `CataclysmSkillEffects.cpp` where the ended effect's removal is heard.
#: The stats a summoner's row gives its gadgets added one more on 2026-10-13,
#: asked by the one helper `ACataclysmMinion::SummonersGadgetStat` with the
#: gadget's type tags; the first stat it is asked for is the flag by which a
#: gadget chooses the enemy with the most health.
#: The flag by which a skill in the Ultimate slot has no cooldown and a mana
#: cost that doubles with each paid use added one more on 2026-10-15, asked
#: with no tags by `UCataclysmGameplayAbility::UltimateCostDoublesByARow`, the
#: one helper Mana Weaver's ten-piece bonus is read through.
#: The percent of what reaches a nearby ally's health that its wearer takes
#: added one more on 2026-10-15, asked with no tags by
#: `UCataclysmAllyDamageShare::PercentHeldBy`, of the struck character and of
#: every character beside it, from the damage branch of the vital set.
#: The percent of a point-blank skill's blow that each ally inside its area is
#: struck for added one more on 2026-10-15, asked with the skill's tags by
#: `UCataclysmAreaShareOnAllies::PercentHeldFor`, through
#: `UCataclysmSkillTemplate::AreaShareOnAlliesPercent`.
#: The flag by which a slot's key places a skill gadget added one more on
#: 2026-10-16, asked with the slot's skill tags by
#: `UCataclysmAbilitySystemComponent::SlotIsASkillGadget`, from the press and
#: from the skill bar.
#: The chance the Null Emperor ten-piece's aura consumes an enemy's shot added
#: one more on 2026-10-17, asked with no tags by
#: `UCataclysmVoidAura::ConsumeChanceOf`, for each shot in flight near a
#: wearer and for the line above the bars.
#: The three figures of a reprieve from a lethal blow added one more on
#: 2026-10-18, asked with no tags by
#: `UCataclysmAbilitySystemComponent::LethalHitReprieveFigure`.
#: Brute's Heart's Ground Pound added two more on 2026-10-18: the one helper
#: `UCataclysmGroundPound::StatOf` its five stats are asked through, and the
#: wearer's armour the pound strikes with, asked as the armour nova asks it.
#: Warlord's Will's Warhound added one more on 2026-10-18: its summoner's
#: armour, which each of its hits is a share of, asked as the armour nova asks
#: it. Its four stats are asked through `SummonerStat`, already listed.
#: Brute's Heart's taunt aura added one more on 2026-10-18: the one helper
#: `UCataclysmTauntAura::StatOf` its four stats are asked through.
#: Tyrant's Chains' ten-piece added NONE on 2026-10-18: its one stat, the
#: seconds between a Tyrant's Minion's Ultimate casts, is asked through
#: `SummonerStat`, already listed.
#: Reaper's Embrace's six-piece added one more on 2026-10-18: the flag by which
#: a minion's death leaves a Soul, asked with no tags off the commander by
#: `ACataclysmReaperSoul::LeaveFor` from the commander's death hook.
#: Reaper's Embrace's ten-piece added two more on 2026-10-19: the cull per
#: stack of Soul Strike, asked with no tags off the wearer by
#: `UCataclysmAbilitySystemComponent::CullSharePercentAgainst` when its hit
#: lands, and the flag by which a kill spawns a minion, asked with no tags off
#: the killer by `UCataclysmSummonSkill::SpawnOneAtAKill` at its kill.
#: Chronomancer's Time-Lock's ten-piece added one more on 2026-10-19: the
#: one helper `UCataclysmTimeLockRift::StatOf` its seven stats are asked
#: through.
#: "You cannot benefit from buffs applied by allies" added one more on
#: 2026-10-19: the flag by which a character refuses the buffs other
#: characters give it, asked with no tags off the receiver by
#: `UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies`.
#: The flag by which a wearer's own deployable's blast strikes the wearer
#: added one more on 2026-10-19, asked with no tags by
#: `UCataclysmDeployableSelfBlast::HeldBy` at the five places a
#: deployable's blast is struck. The wearer's blow in a projectile's
#: explosion asks the later-hit share with the argument list `HitOne`
#: already hands over in the same file, so it is the same key and none.
#: Corrected on 2026-10-19 when that layer was moved onto development: it
#: was written as 67 beside "added one more", and the ally-buff refusal's
#: 68 had landed below it, so the count after both is 69.
#: NO FIGURE IS KEPT HERE ANY MORE, ruled by the coordinating session on
#: 2026-10-19: a number asserted nowhere had drifted from what it described
#: (69 written, 165 found), so the failure message below prints the count the
#: check measures instead. The dated lines above are kept as the history.
#: The skill trap added two more on 2026-10-19: the flag by which a slot's
#: press places a trap, asked by
#: `UCataclysmAbilitySystemComponent::SlotIsASkillTrap`, and the lock of the
#: skill that press uses, asked by `PressOfASkillTrapSlot`.
#: Traps layer 3 added one more on 2026-10-21: the one helper
#: `SkillTrapFigureOf` in `CataclysmMinion.cpp` that the trap cap bonus and the
#: no-expire flag are asked through.
#: The Edicts of Abstinence and Humility (G7c) added two more on 2026-10-23: the
#: share of the mana a cast took that is also taken from health, asked in
#: `UCataclysmGameplayAbility::ApplyCost` with the skill's tags once mana has
#: been taken; and the flag by which a critical strike deals no extra damage,
#: asked beside the critical multiplier in `CataclysmVitalAttributeSet.cpp`.
#: A damage over time tick worth more while its target moves added two more on
#: 2026-10-23 (#2235): the applier's `dot_damage` asked on a tick with the
#: character it lands on, and the same asked with no target, in
#: `UCataclysmVitalAttributeSet::PostGameplayEffectExecute`.

#: A call site this file must find. THE CONTROL: if the reader breaks, every
#: name looks unused, the inventory looks complete, and nothing below means
#: anything.
A_CALL_SITE_THAT_HANDS_OVER_EVERYTHING = (
    "game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp")

#: A comment in the same file, used to prove the stripping happened at all.
A_COMMENT_IN_THAT_FILE = "NEGATIVE IS CLAMPED AWAY FOR THE SAME REASON"

#: What each optional parameter is when the caller says nothing. Positions are
#: zero-based into the argument list.
DEFAULTS = {3: "-1.0f", 4: "FCataclysmBlowContext()", 5: "-1.0f",
            6: "-1.0f", 7: "false", 8: "nullptr", 9: "-1",
            10: "-1.0f", 11: "-1.0f"}
DISTANCE, STAGGER, TARGET = 6, 7, 8


def code_only(text: str) -> str:
    """`text` with comments and string literals blanked, same length.

    THE SAME LENGTH, so an offset into the result is an offset into the source.

    NOT BY LINE PREFIX. A wrapped expression can continue on a line that opens
    with a star, so "the line starts with `*`" is not the same question as
    "this is inside a comment".
    """
    out: list[str] = []
    i, n = 0, len(text)
    while i < n:
        pair = text[i:i + 2]
        if pair == "//":
            j = text.find("\n", i)
            end = n if j < 0 else j
            out.append(" " * (end - i))
            i = end
        elif pair == "/*":
            j = text.find("*/", i + 2)
            end = n if j < 0 else j + 2
            out.append(" " * (end - i))
            i = end
        elif text[i] == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:min(j + 1, n)])
            i = min(j + 1, n)
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


def arguments_of(code: str, at: int) -> list[str] | None:
    """The call's arguments, split by matching parentheses and whitespace-normalised."""
    opened = code.index("(", at)
    depth, start, args = 0, opened + 1, []
    for k in range(opened, len(code)):
        c = code[k]
        if c in "([{":
            depth += 1
        elif c in ")]}":
            depth -= 1
            if depth == 0:
                args.append(code[start:k])
                return [" ".join(a.split()) for a in args]
        elif c == "," and depth == 1:
            args.append(code[start:k])
            start = k + 1
    return None


def call_sites() -> dict[tuple[str, str], list[str]]:
    """Every non-test call, keyed by file and whole argument list."""
    found: dict[tuple[str, str], list[str]] = {}
    for path in sorted(SOURCE_ROOT.rglob("*.cpp")):
        if "Tests" in path.parts:
            continue
        code = code_only(path.read_text(encoding="utf-8", errors="replace"))
        for m in re.finditer(r"(?<![A-Za-z_])StatForSkill\s*\(", code):
            if code[max(0, m.start() - 2):m.start()].endswith("::"):
                continue          # the definition, not a call
            args = arguments_of(code, m.start())
            if args is None:
                continue
            key = (path.relative_to(REPO_ROOT).as_posix(), ", ".join(args))
            found[key] = args
    return found


INVENTORY = {
    # WAR'S SPEAR (2026-12-30): which body a machine wears when an enchantment gives it another (the wider ballista, the barbed stakes).
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinionBodies.cpp',
     'FName(Wears->WithStat), Asking, 0.0f'):
        "what an enchantment gives a machine's body, read on its summoner with the tags of the machine and of the skill that placed it (and of "
        "the skill inside a trap); it chooses a model and no blow, so there is no target and no damage to hand over",
    # THE NEW-CODE DRAWBACKS' SLICE 5 (2026-12-18): D2-4 and D2-5, two flags read on the actor whose hit it is, with no
    # skill tags, because the rules are of the hit rather than of one skill and the rows that grant them name none.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmChanceRolls.cpp',
     'FName(RuleStat), FGameplayTagContainer(), 0.0f'):
        "whether a hit's attacker holds a rule of the hit's chance rolls, read where a chance is rolled or an ailment "
        "is about to be applied; the rule is the same for every blow, target and skill, so none is handed over",
    # THE NEW-CODE DRAWBACKS' SLICE 1 (2026-12-18): D1-1, D1-2 and D3-4, three flags or figures read with the skill's
    # own tags and nothing else, each as a rule of one use rather than of a blow's damage.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(OneEnemyPerUseStat), SkillTags, 0.0f'):
        "whether a use may strike only one enemy, read on the striker with the blow's skill tags before the blow is "
        "dealt; it decides whether there is a blow, so nothing of the blow is in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmAbilitySystemComponent::OneEnemyPerUseStat), SkillTags, 0.0f'):
        "the same flag, read by the sweep to choose the use's one enemy before any blow is built",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmAbilitySystemComponent::SameSkillTwiceRefusedStat), SkillTags, 0.0f'):
        "whether the skill last used is refused, read with the skill's tags as a press is judged; no use, blow or "
        "target exists yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmAbilitySystemComponent::AimOffsetDegreesStat), SkillTags, 0.0f'):
        "the largest angle a use's aim is turned by, read with the skill's tags as the use begins; no blow or target "
        "is in hand",
    # THE NEW-CODE DRAWBACKS' SLICE 6 (2026-12-18): D2-2, a flag read with the blow's skill tags and nothing else.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(FirstHitDealsNoDamageStat), SkillTags, 0.0f'):
        "whether the wearer's first hit on each enemy is refused, read on the striker with the blow's skill tags before "
        "the blow is dealt; it decides whether there is a blow, so nothing of the blow is in hand yet",
    # ISSUE #3098: `Given` in `UCataclysmShapeParamRows`, whether a `shape_<key>_<word>` row reaches a skill, asked with
    # the skill's own tags as a use begins (`PreActivate`) or when a reader outside a use asks `CurrentParams`.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmShapeParamRows.cpp',
     'FName(Stat), Tags, 0.0f'):
        "whether a shape word row reaches the skill, asked of its owner with the skill's tags as a use begins or "
        "outside one; it changes the skill's parameters, so there is no blow or target in hand",
    # THE FINISHING OF THE DEATH CATACLYSM, SLICE C (2026-11-26).
    # THE SINGULARITY'S STAGE 3 (2026-12-22): how an area skill strikes.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAreaStrikes.cpp',
     'FName(Stat), Tags, 0.0f'):
        "whether and how the Singularity's nodes change an area strike, asked of the striker with the skill's tags before "
        "anybody is looked for, or with none for Fixed Star; no blow or target in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmAreaStrikes::CollapseMorePerFervourStat), SkillTags, 0.0f'):
        "whether Collapsing Star takes this use's bar, asked of the user with the skill's tags before the use is paid for; no "
        "blow or target in hand",
    # AND WHAT THE ENEMIES NEAR A STRUCK ONE TAKE, and where shots and the player go.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNeighbourHits.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "whether and how much a hit, a control or an enemy's hit does to the enemies near, asked of the holder; each node speaks "
        "of every hit and names no skill, and its figure is of the hit in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFreefall.cpp',
     'FName(MetresStat), SkillTags, 0.0f'):
        "how far Freefall looks for an enemy, asked with the attack's tags before anybody is struck",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFreefall.cpp',
     'FName(MetresStat), Tags, 0.0f'):
        "the same distance asked with the basic attack's tags of a click, before the attack is used",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmOrbit.cpp',
     'FName(UCataclysmOrbit::CaughtShotsWeaponPercentStat), FGameplayTagContainer(), 0.0f'):
        "what a shot Orbit caught deals, of the holder's weapon damage; no skill dealt it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmProjectile.cpp',
     'FName(SeeksTheCrowdMetresStat), InSkillTags, 0.0f'):
        "how far Lens lets a shot look for an enemy, asked with its tags as it is fired; nobody is struck yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDetonation.cpp',
     'FName(Stat), Tags, 0.0f'):
        'a summoner\'s detonation stat read with the detonated minion\'s type tags at the detonation, the release, '
        'the lifespan\'s end or the blow it names; no blow or target in hand, the minion asking being named through '
        'SummonerMultiplierFor where a row reads it',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmHordeAscendant.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        'the Horde Ascendant\'s reach and share, read on the player as a skill use is answered; no blow or target '
        'in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(UCataclysmDetonation::ExtraRaiseChanceStat), Asked, 0.0f'):
        'Teeming Grave\'s chance of one more minion, read on the caster with the summon skill\'s tags and the raised '
        'minion\'s as it is raised; no blow or target in hand',
    # THE DEATH LINE'S FINISHING SLICE E (2026-11-26): `UCataclysmShadowImages::StatOf`, one asker for the Shadow's
    # last vows' six stats -- Afterimage's flag and Shadow Step's metres with the movement skill's tags, Shadow Clone's
    # count and seconds with none, Flurry of the Dead's extra strikes with the hit's skill tags, after the hit has
    # landed. Each is about the wearer and its own state (the Fervour held); none is a blow's or a target's.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmShadowImages.cpp',
     'FName(Stat), Tags, 0.0f'):
        "the Shadow's last vows' own stats (the Death line's finishing slice E), asked of the wearer with the "
        "skill's tags or none; each is about the wearer, and Flurry of the Dead's is asked after the hit has landed",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRemains.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "every remains stat, read off the player with no tags by UCataclysmRemains::StatOf: whether remains are left, "
        "a raise's reach, reserve and chance, a detonation's flag, share, increase and ailments, a follower's chance, "
        "and the two vows' flags and Many Made One's reduction (the Death finish's slice D, 2026-11-26); none has a "
        "blow, a skill or a target in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(UCataclysmAbilitySystemComponent::AuraSharesImmunitiesStat), FGameplayTagContainer(), 0.0f'):
        'a flag read on an aura\'s caster at each pulse, saying whether the allies '
        'inside share its immunities; a pulse has no blow or target in hand; issue #1833',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRisenImps.cpp',
     'FName(NecrosisRiseSecondsStat), FGameplayTagContainer(), 0.0f'):
        'how long an imp raised by a necrosis kill lasts, asked of the killer when '
        'something it killed dies; the kill is over and no blow or skill is in hand; issue #1833',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ResummonedAfterSecondsStat), FGameplayTagContainer(), 0.0f'):
        'how long a summoner waits before a lost minion is summoned again, asked of '
        'the summoner when its minion dies, with no blow or skill of its own in hand; issue #1833',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSharedBuffs.cpp',
     'FName(UCataclysmAbilitySystemComponent::NearbyAlliesMoreDamageStat), NoTags, 0.0f'):
        '"Nearby allies gain 10-20% more damage", read in a regeneration step on the wearer with no blow, target or skill in hand; issue #1833',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSharedBuffs.cpp',
     'FName(UCataclysmAbilitySystemComponent::SelfBuffSharedWithinMetresStat), NoTags, 0.0f'):
        "how far a running self buff's More damage reaches allies, read in the same step; a reach belongs to the wearer and not to one skill; issue #1833",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSharedBuffs.cpp',
     'FName(UCataclysmAbilitySystemComponent::SupportBuffSharedWithinMetresStat), NoTags, 0.0f'):
        "how far a Support skill's More damage reaches allies, read in the same step for the same reason; issue #1833",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f'):
        "the wearer's own armour, which an armour nova strikes nearby enemies "
        'with when it blocks; no skill and no blow of its own is in hand, and the '
        'blow it blocked belongs to the attacker; issue #1833',
    # THE WAR TREES' WINDOW 2 (2026-11-28): three switches and figures of the player's, with no skill or blow in hand.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(ACataclysmMinion::GadgetEmpowerFreeEverySecondsStat), FGameplayTagContainer(), 0.0f'):
        "Rapid Deployment's period, read when a gadget is placed",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(ACataclysmMinion::TrapReuseMorePercentStat), FGameplayTagContainer(), 0.0f'):
        "Reinforced Housing's more per triggering, a figure of the player's applied to the trap's blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(TrapLastSurpriseStat), FGameplayTagContainer(), 0.0f'):
        "The Last Surprise's switch, read when a trap is triggered",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'Stat, FGameplayTagContainer(), GetNumericAttributeBase(MaxHealth)'):
        "maximum health worked out again with the character's state now, so a "
        'row sized by the minions held reaches the attribute; no tags, because '
        'the fold it corrects had none, and no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "the two numbers Behind the Veil states -- how far a Ritualist's "
        'minions draw nearby enemies off their summoner, and how many '
        'minions that takes -- asked of the character a creature would '
        'otherwise attack. No tags, because both are properties of that '
        'character and not of any skill, and no blow is in hand: the '
        'question is asked while a creature chooses whom to attack, '
        'before anything is thrown',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(MinionReserveReductionStat), Tags, Theirs->GetNumericAttribute(Stat)'):
        "Crowned's reduction of what one minion, gadget or trap reserves, "
        "asked with the making skill's tags or the kind's type row tags so a "
        'row scoped to a keyword reaches only what it names, with the '
        'attribute as the fallback; no blow is in hand, because it is asked '
        'when the thing is made. Issue #2787 moved it here from the skill '
        "templates' FervourReserveFor so minions no skill makes ask it too",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(MinionReservePercentLessStat), Tags, 0.0f'):
        'the percentage less that one minion, gadget or trap reserves, '
        "asked with the same tags as Crowned's reduction beside it so a "
        'row requiring Type.Deployable or Type.Trap reaches only those; '
        'no attribute, so nought is the fallback, and no blow is in hand. '
        "Issue #2787, branch B. The call it replaced, the skill templates' "
        "PassiveStatFor for The Swarm's minion cap, went with the cap",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(MinionDeathTakesNearestEnemyStat), FGameplayTagContainer(), 0.0f'):
        "Dominion's flag, asked when a follower has died and no blow is in "
        'hand; no attribute, so nought is the fallback. The owner\'s '
        'Ritualist tree edit of 2026-12-20',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(MinionReserveAddedStat), Tags, 0.0f'):
        "Hive Mind's Fervour added to what one follower reserves, after every "
        'reduction, asked with the same tags as the two beside it; no '
        'attribute, so nought is the fallback, and no blow is in hand. The '
        "owner's Ritualist tree edit of 2026-12-20",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(ManaReserveReductionStat), Tags, 0.0f'):
        'the points of percentage taken off what one held aura reserves, asked with '
        "the aura's tags so a row requiring Slot.Aura reaches only auras; no "
        'attribute, so nought is the fallback, and no blow is in hand. Ruled '
        "2026-11-27 under the owner's choice to reserve rather than drain",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(ManaReservePercentLessStat), Tags, 0.0f'):
        'the summed percentage less that one held aura reserves, asked with '
        "the aura's tags as the flat reduction beside it is; no attribute, so "
        'a negative row survives and nought is the fallback; held to 75 by '
        'ReservedAfterReductions. Ruled 2026-11-27',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(TEXT("minion_hits_count_as_yours")), FGameplayTagContainer(), 0.0f'):
        "Conduit, asked of the top of a follower's chain of command for "
        'every follower, thralls included; a keystone with no attribute, so '
        'nought is the fallback, and no tags because it names no skill. '
        'Moved here from the minion on 2026-12-20',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmCommand.cpp',
     'FName(ReservedFervourSpentPercentStat), Tags, 0.0f'):
        "Bound Offering's share of a reserve held that counts as Fervour "
        "spent, asked with the making skill's tags when a skill made the "
        'follower and none otherwise; no attribute, so nought is the '
        "fallback, and no blow is in hand. The Death trees' slice C3b",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(FervourSpentReturnedPercentStat), Tags, 0.0f'):
        "Cinders Kept's share of a spend returned later, asked with the "
        "spending skill's tags when a skill spent and none otherwise; no "
        "attribute, so nought is the fallback, and no blow is in hand. The "
        "Death trees' slice C3c",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(FervourSpentRegainedChancePercentStat), Tags, 0.0f'):
        "Unspent's chance to regain a whole spend, asked with the spending "
        "skill's tags as Cinders Kept's share is; no attribute, so nought, "
        "no chance, is the fallback, and no blow is in hand. The Soul "
        "Collector tree's slice 3",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(HusksPerTenFervourSpentStat), Tags, 0.0f'):
        "Spent Souls Rise's husks for each whole 10 Fervour spent, asked "
        "with the spending skill's tags as Unspent's chance is; no attribute, "
        "so nought, no husk, is the fallback, and no blow is in hand. The "
        "Soul Collector tree's slice 8b",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(WearModifiersAboveFervourPointsStat), FGameplayTagContainer(), 0.0f'):
        "Wearer of the Dead's Fervour gate, asked at a kill with no skill's "
        "tags since a kill lends to the character, not a skill; no attribute, "
        "so nought, no gate, is the fallback. The Soul Collector tree's slice 3",
    ('game/Source/Cataclysm/Dungeon/CataclysmDungeonGameMode.cpp',
     'FName(UCataclysmAbilitySystemComponent::PhylacteryStat), FGameplayTagContainer(), 0.0f'):
        "Phylactery's percent off the three maxima, asked with no tags because "
        'the revival is for dying and not for a skill; no attribute, so '
        "nought, no revival, is the fallback, and the death it answers may be "
        "a tick with no blow. The Soul Collector tree's slice 8a, replacing "
        "slice C3c's seconds between two saves",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(MovementOnCooldownFervourCostStat), SkillTagsForStats(), 0.0f'):
        "Borrowed Step's Fervour for a movement skill used on cooldown, asked "
        "with the skill's own tags; no attribute, so nought is the fallback, "
        "and no blow is in hand. The Death trees' slice C3c",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(CooldownsRecoverFasterPercentStat), FGameplayTagContainer(), 0.0f'):
        "the fourth Soul Collector vow's faster cooldown recovery, asked on "
        "the regeneration step with no tags because it reaches every skill's "
        "cooldown; no attribute, so nought is the fallback, and no blow is in "
        "hand. The Death trees' slice C3d",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(FervourThresholdSpiritWeaponPercentStat), FGameplayTagContainer(), 0.0f'):
        "Tolling Count's spirit, a percent of weapon damage, asked on the "
        "regeneration step with no tags because the spirit is no skill's "
        "hit; no attribute, so nought is the fallback, and no blow is in "
        "hand. The Soul Collector tree's slice 4",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HealthRestoredOnKillOfCurrentPercentStat), FGameplayTagContainer(), 0.0f'):
        "Last Breath's share of current health on a kill, asked with no tags "
        "because the heal is no skill's; no attribute, so nought is the "
        "fallback, and the blow that killed is not handed over: the heal "
        "reads no blow's kind. The Soul Collector tree's slice 4",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HealthRestoredOnCriticalKillStat), FGameplayTagContainer(), 0.0f'):
        "Clean Kill's share of maximum health on a kill by a critical strike, "
        "asked with no tags because it is for the kill and not a skill; no "
        "attribute, so nought is the fallback. The Death trees' slice C4a",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(FollowerKillsCountAsYoursStat), FGameplayTagContainer(), 0.0f'):
        "Death's Toll's switch, asked at a follower's kill with no tags for the "
        "same reason; no attribute, so nought is the fallback. The Death trees' "
        "slice C4b2",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(OverkillExplosionRadiusMetresStat), FGameplayTagContainer(), 0.0f'):
        "Passed On's radius, asked in the kill's event loop for a passive node's "
        "overkill explosion row, with no tags because it is for the kill and not a "
        "skill; no attribute, so nought, the old radius, is the fallback. The "
        "Death trees' slice C4c1",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAilments.cpp',
     'FName(Kind.Stat), SkillTags, FromAttribute, SkillHealthCostPercent, FCataclysmBlowContext(), -1.0f, Against.Metres, Against.bStaggered, Against.Target'):
        "an ailment's chance, asked with the skill's tags so a row scoped to "
        'a kind of skill reaches it, and with the enemy struck where there is '
        "one, for the Avatar of Madness' Bad Company and Wear It Down "
        '(2026-12-22); no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMadness.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, Enemy ? UCataclysmTargeting::MetresBetween(System->GetAvatarActor(), Enemy) : -1.0f, UCataclysmSkillEffects::IsStaggered(Enemy), Enemy'):
        "every stat of the Avatar of Madness that has no attribute, asked with "
        'the enemy in hand and no tags, because none is about a skill; no '
        'blow of the character is in hand (2026-12-22)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAilments.cpp',
     'FName(Kind.MagnitudeStat), SkillTags, Held, SkillHealthCostPercent'):
        "an ailment's chance and magnitude, asked with the skill's tags "
        'so a row scoped to a kind of skill reaches it; no blow is in '
        'hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAilments.cpp',
     'FName(MinionStatFor(Kind.Stat)), MinionTags, 0.0f'):
        "a minion's own chance to apply an ailment, asked of its summoner "
        "with the minion's tags so a row scoped to a kind of minion reaches "
        'it; no skill and no blow is in hand. Issue #3098, Part 6',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAilments.cpp',
     'FName(MinionStatFor(Kind.MagnitudeStat)), MinionTags, NormalMagnitude'):
        "a minion's own ailment magnitude, beside its chance, asked of its "
        "summoner with the minion's tags; no skill and no blow is in hand. "
        'Issue #3098, Part 6',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmContagion.cpp',
     'FName(AuraDurationStat), FGameplayTagContainer(), 0.0f'):
        "an aura's duration and chance, asked of the character rather "
        'than of a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmContagion.cpp',
     'FName(CopiedSecondsStat), FGameplayTagContainer(), 0.0f'):
        "how long Doctrine Made Flesh's copies last, asked of the character "
        'once a second; no skill and no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmContagion.cpp',
     'FName(TormentChanceStat), FGameplayTagContainer(), 0.0f'):
        "an aura's duration and chance, asked of the character rather "
        'than of a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmContagion.cpp',
     'FName(DeathChanceStat), FGameplayTagContainer(), 0.0f'):
        "an aura's duration and chance, asked of the character rather "
        'than of a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageCalculation.cpp',
     'FName(MinionAllResistancesStat), Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags(), 0.0f'):
        "the minion all resistances affix on the follower's commander, asked with the minion's own tags "
        "(a thrall's are the thrall minion tags) as every minion stat is; no state and no blow, because no row "
        'on it carries a condition (minion gear step 2, 2026-12-19)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(MinionLifeLeechStat), ItsTags, 0.0f'):
        "the minion life leech affix on the dealer's commander, asked with the minion's own tags (a thrall's "
        "are the thrall minion tags); no state and no blow, because no row on it carries a condition "
        '(minion gear step 2, 2026-12-19)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(TEXT("life_leech")), AsTags, TheirVitals ? TheirVitals->GetLifeLeech() : 0.0f'):
        "under Conduit, the commander's own life leech, paid to the minion that dealt the blow; asked with the "
        "minion's tags and what the blow physically is, the attribute as the fallback, as the commander's own "
        'leech is asked. The project owner ruled on 2026-12-20 that it heals the minion and never the commander',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(TEXT("energy_shield_leech")), AsTags, TheirVitals ? TheirVitals->GetEnergyShieldLeech() : 0.0f'):
        "under Conduit, the commander's own energy shield leech, paid into the dealing minion's energy shield "
        'when it has one; asked as the life leech beside it is (2026-12-20)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageCalculation.cpp',
     'FName(MinionDamageTakenReductionStat), Minion ? Minion->TypeTags : UCataclysmCommand::ThrallMinionTags(), 0.0f'):
        "the minion damage taken reduction affix on the follower's commander, asked with the minion's own tags "
        "(a thrall's are the thrall minion tags) as every minion stat is; no state and no blow, because no row "
        'on it carries a condition (2026-12-19)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageCalculation.cpp',
     'FName(Stat), Tags, FromAttribute, -1.0f, Blow'):
        "the defender's own stats, asked WITH THE BLOW so a row about "
        'the hit being melee, ranged or a spell can be judged; and, for a '
        "damage over time tick only, with the tick's own tags (ruled "
        '2026-10-06) so a row may require the bleed tag or the damage over '
        'time parent. A tick has no blow and a hit passes no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageConversion.cpp',
     'FName(UCataclysmDamageConversion::ActiveStat), FGameplayTagContainer(), System->GetNumericAttribute(Flag)'):
        'how much of one damage type becomes another, a property of the '
        'attacker',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(SharedDebuffDamageStat), FGameplayTagContainer(), Source->GetNumericAttribute(Attribute)'):
        'what a debuff this character carries is worth, with no blow in '
        'hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(DurationStat), AppliedTags, Held'):
        'how long an effect lasts on this character, asked with the tags of '
        'the effect being applied (ruled 2026-10-06) so a row may require '
        'the bleed tag or the damage over time parent; no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(DoNotExpireStat), FGameplayTagContainer(), 0.0f'):
        'what a debuff this character carries is worth, with no blow in '
        'hand',
    # THE WAR CLASSES' FERVOUR, slice C of plan_death_and_war.md, 2026-11-24.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(Stat), Tags, 0.0f'):
        "a War class's Fervour rate, asked at its event with that event's "
        'tags (a hit, a block, a critical strike, a trap or gadget placed, a '
        'trap triggered, a device blow); the blow is not handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(OutOfCombatDecayPerSecondStat), FGameplayTagContainer(), 0.0f'):
        'the War decay, asked on a timer with no blow, target or skill in '
        'hand',
    # THE OWNER'S BULWARK TREE EDIT, 2026-12-21.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(HitShareTakenFromFervourStat), FGameplayTagContainer(), 0.0f'):
        "Unbroken's share of a hit taken, asked at the hit with the wearer's "
        'state only; its row is stated on the Fervour held, not on the blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(LethalHitPaidFromFervourStat), FGameplayTagContainer(), 0.0f'):
        "Bloodied but Unbroken's flag, asked at a killing hit; an "
        'unconditioned flag, so nothing more is handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(FCataclysmWarFervour::FervourSpentHealCapStat), FGameplayTagContainer(), 0.0f'):
        "Last Resort's cap, asked when its heal is paid; an unconditioned "
        'share, so nothing more is handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(UCataclysmRegeneration::RegenerationOfMitigatedFromHitsStat), FGameplayTagContainer(), 0.0f'):
        "Flesh Oath's share, asked when a hit is recorded, only to keep no "
        'record for a character without it',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(RegenerationOfMitigatedFromHitsStat), FGameplayTagContainer(), 0.0f'):
        "Flesh Oath's share, asked at each regeneration step as `RateOf` asks, "
        'with no blow, target or skill in hand',
    # THE BERSERKER'S STATES, 2026-11-25.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(WrathOnFullFervourStat), NoTags, 0.0f'):
        "whether a full pool begins Wrath, asked when the pool moves and on "
        'a timer, with no blow or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(FrenzyOnFullFervourStat), NoTags, 0.0f'):
        "whether a full pool begins Frenzy, asked as Wrath's flag is",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(BerserkingDamagePerFervourStat), '
     'FGameplayTagContainer(UCataclysmDamageCalculation::MeleeTag()), 0.0f'):
        'whether the character holds Berserking at all, asked with the '
        'melee tag its row is scoped to and no blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(BerserkingDamagePerFervourStat), SkillTags, 0.0f'):
        "Berserking's damage for each point consumed, asked as an attack "
        "begins with the attack's tags; no blow is resolved yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(DrainPerSecondStat), FGameplayTagContainer(), 0.0f'):
        'the drain, asked on a timer with no blow, target or skill in hand',
    # THE FERVOUR SPENDS, 2026-11-25.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CostPerNegatedBlockStat), FGameplayTagContainer(), 0.0f'):
        "Iron Will's cost, asked where a negated block is announced, after "
        'the blow resolved; the blow is not handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(LethalBlowHealthPerTenFervourStat), FGameplayTagContainer(), 0.0f'):
        "Undying's restore, asked inside a lethal blow's saves with the "
        "wearer's state; the blow is not handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CostPerExtraEnemyHitStat), SkillTags, 0.0f'):
        "Cleave's cost, asked as an attack begins with the attack's tags; no "
        'blow is resolved yet',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(GainPerExtraEnemyHitPaidStat), SkillTags, 0.0f'):
        "Cleave's gain, asked beside its cost",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(LostToRegenerationStat), FGameplayTagContainer(), 0.0f'):
        "Blood Tithe's loss, asked when regeneration restores health; no "
        'blow, target or skill is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(RegenerationPerLossStat), FGameplayTagContainer(), 0.0f'):
        "Blood Tithe's step, asked beside its loss",
    # RIPOSTE, VENGEFUL DISCHARGE AND CRIMSON TIDE, 2026-11-25.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(RiposteShareOfBlockedStat), FGameplayTagContainer(), 0.0f'):
        "Riposte's share, asked where a block is announced, before its cost is taken; the blow is not handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(RiposteFervourCostStat), FGameplayTagContainer(), 0.0f'):
        "Riposte's cost, asked beside its share",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(RiposteStunSecondsAtMaximumStat), FGameplayTagContainer(), 0.0f'):
        "Riposte's stun, asked beside its share, before the cost is taken",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(PulseDrainPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "Vengeful Discharge's drain, asked on a timer with no blow, target or skill in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(PulseRadiusMetresStat), FGameplayTagContainer(), 0.0f'):
        "the pulse's radius, asked when that drain empties the pool",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(PulseAppliesBleedStat), FGameplayTagContainer(), 0.0f'):
        "the pulse's bleed flag, asked beside its radius",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(HealthPerTenFervourSpentStat), FGameplayTagContainer(), 0.0f'):
        "Crimson Tide's heal, asked at every spend and drain with the wearer's state; no blow is handed over",
    # SKULL SPLITTER AND DEATHMARK, 2026-11-25: each asked at a critical strike with the crit's skill tags and the
    # wearer's state (Wrath and the weapon for Skull Splitter's percent and cost); the creature struck is not handed
    # over, since none of them asks about it.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CritArmorRemovedInWrathStat), SkillTags, 0.0f'):
        "Skull Splitter's percent a stack, asked at a critical strike under Wrath and a two-handed weapon",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CritArmorSecondsStat), SkillTags, 0.0f'):
        "Skull Splitter's seconds, asked beside its percent",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CritArmorFervourCostStat), SkillTags, 0.0f'):
        "Skull Splitter's cost, asked once its percent and seconds are known",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(CritArmorStackCapStat), SkillTags, 0.0f'):
        "Skull Splitter's cap, asked once the cost is paid",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(DeathmarkPercentStat), SkillTags, 0.0f'):
        "Deathmark's percent, asked at a critical strike",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(DeathmarkSecondsStat), SkillTags, 0.0f'):
        "Deathmark's seconds, asked beside its percent",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(DeathmarkFervourCostStat), SkillTags, 0.0f'):
        "Deathmark's cost, asked once its percent and seconds are known",
    # BLOOD PRICE, 2026-11-25: asked as the pool empties, with the wearer's state and no tags.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(BloodPricePercentStat), FGameplayTagContainer(), 0.0f'):
        "Blood Price's percent of the maximum, asked as the pool empties",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(BloodPriceSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Blood Price's seconds, asked beside its percent",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'Stat, Context, Plain'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(LossSuppressedStat), Healing, 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerSecondStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(FromMinionsStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyInReachStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(DecayPerSecondStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(DecayGraceMetresStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerCastStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(OnDroppingLowStat), FGameplayTagContainer(), Resource->GetFervourOnDroppingLow()'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HealthRestoredOnKillStat), FGameplayTagContainer(), 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(IncreasedDamageBoughtPerExtraEnemyHitStat), SkillTags, 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyHitStat), SkillTags, 0.0f'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(OnMinionDeathStat), FGameplayTagContainer(), Resource->GetFervourOnMinionDeath()'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(OnEnemyDeathNearbyStat), FGameplayTagContainer(), Resource->GetFervourOnEnemyDeathNearby()'):
        'class resource generation, asked on a timer with no blow, '
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(OnFarEnemyDeathToAFollowerStat), FGameplayTagContainer(), 0.0f'):
        "class resource generation at a death a follower made, which is no "
        'skill of any kind: no blow, target or skill in hand; nought is the '
        'fallback because the stat has no attribute (the Necromancer tree '
        'edit, 2026-12-21)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(TEXT("cooldown_reduction")), SkillTags, AbilitySystem->GetNumericAttribute(Reduction)'):
        'the cooldown reduction, asked with the tags of the skill so a row '
        'scoped to a slot or a keyword reaches it; the attribute is the '
        'fallback for a character with no recorded rows. Issue #2000 '
        'replaced a rate lookup here that read the wrong bucket.',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(UCataclysmSkillSlots::CooldownLengtheningStat), SkillTags, 0.0f'):
        'how much longer the cooldown is, asked with the tags of the skill so '
        'a row scoped to a slot reaches only that slot; nought is the '
        'fallback because the stat has no attribute. Issue #1994.',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(UCataclysmSkillSlots::CooldownRecoveryStat), SkillTags, 0.0f'):
        'how much faster the cooldown recovers (issues #1820 and #41, the '
        'dungeon rule Fragmented Reality), asked with the tags of the skill '
        'as the reduction and the lengthening beside it are; nought is the '
        'fallback because the stat has no attribute, and there is no blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(TEXT("cooldown_skip_chance")), FGameplayTagContainer(), 0.0f'):
        'the chance a skill does not go on cooldown, asked of the '
        'character',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(ManaCostAlsoTakenFromHealthPercentStat), SkillTagsForStats(), 0.0f'):
        'the share of the mana a cast took that is also taken from health, the '
        'Edict of Abstinence (G7c), asked with the tags of the skill once mana '
        'has been taken; its only row carries no condition, so no blow or '
        'target is needed; nought is the fallback because the stat has no '
        'attribute.',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmDamageCalculation::CriticalStrikesDealNoExtraDamageStat), CriticalTags, 0.0f'):
        'the flag by which a critical strike deals no extra damage, the Edict '
        'of Humility (G7c), asked of the attacker with the blow\'s tags beside '
        'the critical multiplier; its only row carries no condition, so no '
        'target, distance or stagger is handed over; nought is the fallback '
        'because the stat has no attribute.',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(ManaCostAsCurrentHealthPercentStat), SkillTagsForStats(), 0.0f'):
        'the share of current health a cast pays instead of its mana, asked '
        'with the tags of the skill; its only row carries mana_below, which '
        'reads the caster\'s own mana, so no blow or target is needed; nought '
        'is the fallback because the stat has no attribute. Issues #1820 and '
        '#41.',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmHealthDebt.cpp',
     'FName(UnpayableBecomesDebtStat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute(Flag)'):
        "the health debt's own rates, read off the character",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmHealthDebt.cpp',
     'FName(ClearedOnDroppingLowStat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute(Flag)'):
        "the health debt's own rates, read off the character",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(Stat), SkillTags, FromAttribute'):
        'how much a leech returns, asked with the tags of the skill that dealt '
        'the hit (issue #947) after the blow has already resolved',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(TEXT("life_leech")), FGameplayTagContainer(), Vitals->GetLifeLeech()'):
        'how much a leech returns, asked of the character after the '
        'blow has already resolved',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLowHealthRelief.cpp',
     'FName(UCataclysmHealthDebt::ClearedOnDroppingLowStat), NoTags, AbilitySystem->GetNumericAttribute(Cleared)'):
        "a relief that reads only the character's own health",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLowHealthRelief.cpp',
     'FName(UCataclysmFervour::OnDroppingLowStat), NoTags, AbilitySystem->GetNumericAttribute(Fervour)'):
        "a relief that reads only the character's own health",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "a minion's own health and damage, asked with an empty tag "
        'container',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNova.cpp',
     'FName(WeaponDamageStat), FGameplayTagContainer(), 0.0f'):
        "a nova's own figures, asked before it strikes anything",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(HealthCostStrikeStat), FGameplayTagContainer(), 0.0f'):
        "what a skill's health cost deals to the enemies near, Exsanguinate; "
        "the strikes carry no skill's tags, so none is asked with",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(HealthCostCooldownSecondsStat), FGameplayTagContainer(), 0.0f'):
        "what a skill's health cost takes off the other cooldowns, Blood "
        'Tithe; it is for the cost and not for one kind of skill',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(MeleeHitsReturnDamageTakenStat), FGameplayTagContainer(), 0.0f'):
        'the share of the health enemy hits took that a melee hit gives back, '
        'Flesh Craver; the caller has already asked whether the hit is melee',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(SpentOnABigHitStat), FGameplayTagContainer(), 0.0f'):
        "Stigmatic's switch, asked of the character a big hit would strike; "
        'the hit is the attacker\'s and its skill is not asked about',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(DamageOverTimeDealtAtOnceStat), FGameplayTagContainer(), 0.0f'):
        "Flagellant's switch, asked of whoever laid the damage over time; it is "
        'for all of it together, so no one ailment is asked with',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(FervourShortfallPaidFromHealthStat), FGameplayTagContainer(), 0.0f'):
        "Sanguine Ledger's switch, asked before a use is paid for; the skill's "
        'slot has already said that it is the Ultimate, so no tag is asked with',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNova.cpp',
     'FName(OverflowDamagePerFervourStat), FGameplayTagContainer(), 0.0f'):
        "what a second's overflow of Fervour deals, Communion of Pain; no "
        'skill and no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNova.cpp',
     'FName(DamagePerSharedDebuffStat), FGameplayTagContainer(), 0.0f'):
        'what each shared debuff deals in a second, Doctrine of Pain; no '
        'skill and no blow is in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNova.cpp',
     'FName(LeechRestoredHarmsStat), FGameplayTagContainer(), 0.0f'):
        "Wounds That Feed's switch, asked once a second with no skill and no "
        'blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmProjectile.cpp',
     'FName(UCataclysmDamageCalculation::ProjectileLaterHitDamageStat), SkillTags, UCataclysmDamageCalculation::NormalProjectileLaterHitDamage'):
        "the share a projectile's later contact keeps (issue #1686), with "
        "the firing skill's tags; the count of contacts is the "
        "projectile's own, so no blow state is handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmProjectile.cpp',
     'FName(EndBurstMetresStat), InSkillTags, 0.0f'):
        "the radius of a piercing shot's burst where it stops (Siege Bolt), "
        "asked once at firing with the firing skill's tags, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmProjectile.cpp',
     'FName(EndBurstDamageStat), InSkillTags, 100.0f'):
        "the share of the shot's damage that burst deals (Siege Bolt), asked "
        "once at firing with the firing skill's tags, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BurnPassesOnDeathCountStat), SkillTags, 1.0f'):
        "how many enemies a dying burning enemy's burn passes to inside an "
        "aura (Conflagration), asked with the aura's tags when the enemy "
        "dies, which is a death and not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(AuraSetOnEnemyWithinMetresStat), SkillTags, 0.0f'):
        "how far away an aura can be set on an enemy instead of its caster "
        "(Living Pyre's skill enchantment, DEM-FST-U-4, 2026-12-14), asked "
        "with the aura's tags as it goes up, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(KnockbackThrowsIntoOthersPercentStat), SkillTags, 0.0f'):
        "what share of the shoving hit each enemy a knocked-back enemy is "
        "thrown into takes (Molten Crush's skill enchantment, DEM-HAM-H-1, "
        "2026-12-18), asked with the skill's tags after the knockback has "
        "moved the body, and the chained hit is a hit of its own, not the blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(ConsumedIntoOneEnemyStat), SkillTags, 0.0f'):
        "whether a strike scaled by the burns it consumed puts them all into "
        "one enemy (Extinction's skill enchantment, DEM-SW-U-5, 2026-12-18), "
        "asked with the skill's tags as the use chooses whom to strike, "
        "before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(KillDropsACutSecondsStat), SkillTags, 0.0f'):
        "how long a kill's cut lasts during a self buff (Butcher's Heat's "
        "skill enchantment, DEM-AXE-P-6, 2026-12-18), asked with the buff's "
        "tags at a kill, which is a death and not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffCatchesProjectilesMetresStat), SkillTags, 0.0f'):
        "how near the caster an enemy shot is caught during a self buff "
        "(Coil of Embers' skill enchantment, DEM-WHP-P-6, 2026-12-18), asked "
        "with the buff's tags as it goes up and while it looks for shots, "
        "before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(QuarryBringsCommandedStat), SkillTags, 0.0f'):
        "whether marking a quarry brings the caster's creatures to it "
        "(Quarry's skill enchantment, DEM-STF-P-1, 2026-12-18), asked with "
        "the debuff's tags as it lays its marks, which is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(ConsumeSpreadConeMetresStat), SkillTags, 0.0f'):
        "how long a consume burst's cone is (Touch Off's skill enchantment, "
        "DEM-SW-S-6, 2026-12-19), asked with the skill's tags as the burst's "
        "area is chosen, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(RearHitMovesBehindNextMetresStat), SkillTags, 0.0f'):
        "how far a stab from behind moves its user to the next enemy "
        "(Emberpierce's skill enchantment, DEM-DAG-H-2, 2026-12-19), asked "
        "with the skill's tags after the swing's blows have resolved, and the "
        "move is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(FlickerArrivesNearestAimStat), SkillTags, 0.0f'):
        "whether a flicker's arrival goes to the enemy nearest the aim "
        "(Everywhere at Once's skill enchantment, DEM-DAG-U-1, 2026-12-19), "
        "asked with the skill's tags as the arrival chooses where to go, "
        "before its blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffHeldAsAuraStat), SkillTags, 0.0f'):
        "whether a self buff is held as an aura (Burning Wrath's skill "
        "enchantment, DEM-GAX-P-5, 2026-12-19), asked with the buff's tags "
        "at its cost, cooldown, activation and reservation, never at a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ThrallIgnoredByOldPackSecondsStat), SkillTags, 0.0f'):
        "how long a thrall's old pack leaves it alone (Subjugate's skill "
        "enchantment, DEM-STF-U-5, 2026-12-19), asked with the skill's tags "
        "at the take, after the blow has resolved",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SlamOpensBowlsInALineStat), SkillTags, 0.0f'):
        "how many bowls a slam opens in a line ahead (Break the World's skill "
        "enchantment, DEM-HAM-U-4, 2026-12-19), asked with the skill's tags "
        "as the swing connects, before any bowl's blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ImpactEruptsAgainPercentStat), SkillTags, 0.0f'):
        "what share of the skill's figure an impact's eruptions deal (Blood "
        "Pyre's skill enchantment, DEM-FST-S-5, 2026-12-19), asked with the "
        "skill's tags where a shot leaves its ground, after its blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BlinkLeavesADecoySecondsStat), SkillTags, 0.0f'):
        "how long a blink's decoy stands (Foul Wake's skill enchantment, "
        "DEM-WND-M-1, 2026-12-19), asked with the skill's tags after the move "
        "and before the arrival's blow, which it plays no part in",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(HoldCutsMeleeAttackersPercentStat), SkillTags, 0.0f'):
        "what share of a held swing's gathered figure cuts a melee attacker "
        "(Backswing's skill enchantment, DEM-GS-H-5, 2026-12-19), asked with "
        "the skill's tags after a blow taken has resolved, not of the blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StoreSpendStrikesNearestOtherMetresStat), SkillTags, 0.0f'):
        "how far a store's spend reaches the nearest other enemy (Martyr's "
        "Ember's skill enchantment, DEM-FST-P-3, 2026-12-19), asked with the "
        "buff's tags after the spend has been dealt",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(RackThrowsAddedByKillsStat), SkillTags, 0.0f'):
        "the most throws kills may add to one use of a rack (None Spared), "
        "asked with the skill's tags when the rack starts, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(ShadowMarksStat), FGameplayTagContainer(), 0.0f'):
        "how many enemies the character marks (the Death trees' slice C6e, "
        "Deathmark and Two Marks), asked each regeneration step, which is a "
        "clock rather than a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(CritIncreasesToAilmentsStat), FGameplayTagContainer(), 0.0f'):
        "Lethal Dose's share of the critical strike multiplier's increases (the Death trees' slice C6e), asked in "
        "LethalDoseLentBy for RollOnLandedBlow since window death3-w3 made it a reader of its own; no tags: it is "
        "the applier's.",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(PassesThroughEnemiesStat), SkillTags, 0.0f'):
        "Hollow Step's flag (the Death trees' slice C6e), asked in PassesThroughEnemiesFor on the mover with the "
        "movement skill's tags, as every worn-row rider of the skill is; a reader of its own since window death3-w3.",
    ('game/Source/Cataclysm/Character/CataclysmMinionThreat.cpp',
     'FName(DoubleThreatStat), FGameplayTagContainer(), 0.0f'):
        "Guard the Master's double threat flag (slice M3 of the minion threat "
        "build), read only as above nought on the player a blow lands on; a flag "
        "of the player's, not a blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmAbilitySystemComponent::InterposeChanceStat), FGameplayTagContainer(), 0.0f'):
        "the chance a hit is taken by a minion instead (the Death trees' slice "
        "C6e, Interpose), asked of the defender before the hit resolves; the "
        "defender's own chance, not the blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(MinionDamageLeechedStat), FGameplayTagContainer(), 0.0f'):
        "the commander's share of its minion's damage leeched as health (the "
        "Death trees' slice C6d2, Shared Leech), asked of the commander with its "
        "own state; the blow is the minion's, not the commander's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEnemyMoves.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "what a move of an enemy does (the Singularity's tree, stage 2, "
        "2026-12-22): each of its nodes' own figures or switches, asked of the "
        "character that moved it when the move has ended, which is no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEnemyMoves.cpp',
     'FName(HitPullsTheStruckMetresStat), HitTags, 0.0f'):
        "how far a hit pulls the enemy it struck (the Singularity's starting node, 2026-12-22), asked once the hit has "
        "landed, with the hit's tags, which say whether it is the basic attack's; no row states a condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEnemyMoves.cpp',
     'FName(HitPullsTheStruckMetresStat), BasicAttack, 0.0f'):
        "the same distance, asked a frame later when the pull is made, as the basic attack's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNeighbours.cpp',
     'FName(CrowdOfOneStat), FGameplayTagContainer(), 0.0f'):
        "the Singularity's keystone A Crowd of One (2026-12-22), a switch of the "
        "character's own; which enemy it is asked about is judged beside it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNecromancerArmy.cpp',
     'FName(Stat), Tags, 0.0f'):
        "one of the Necromancer's army stats (the Death line's finishing slice "
        "B), asked of the commander with the follower's own tags or the raising "
        "skill's: at a summon, a death, a step or a minion's blow, never with a "
        "blow of the commander's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNecromancerArmy.cpp',
     'FName(SkillsRaiseHusksSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Lich Form's window (the Death line's finishing slice B), asked of the "
        "player at each skill it uses, with its own state; the clock is the "
        "bar's, not the skill's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNecromancerArmy.cpp',
     'FName(DamageSplitWithMinionsStat), FGameplayTagContainer(), 0.0f'):
        "Shared Flesh's flag (the Death line's finishing slice B), asked of the "
        "defender before the hit resolves, as Interpose's chance is; a flag of "
        "the defender's, not the blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(MinionCannotDieAboveHealthPercentStat), FGameplayTagContainer(), 0.0f'):
        "the commander's health share above which a follower does not die (the "
        "Death trees' slice C6d2, Eternal Army), asked where the follower's "
        "health reaches nought; a flag of the commander's, not a blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(RelentlessRegenerationHeldStat), FGameplayTagContainer(), 0.0f'):
        "whether a borrowed Relentless is held (2026-12-16), a flag asked "
        'each regeneration step and by the character sheet, with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(Stat), FGameplayTagContainer(), Stored'):
        'a regeneration tick, which is a clock rather than a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(Stat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute( Attribute)'):
        'a regeneration tick, which is a clock rather than a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRetaliation.cpp',
     'FName(Stat), FGameplayTagContainer(), Held'):
        "retaliation's own figures, read off the character that was hit",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(TEXT("spell_damage")), SkillTags, FromAttribute, SkillHealthCostPercent, FCataclysmBlowContext(), -1.0f, TargetDistanceMetres, bTargetIsStaggered, Target, EnemiesStruckTogether, MetresCharged, ChargeRangeMetres'):
        "the attacker's damage for one blow, and the only call that "
        'hands over the whole blow: distance, stagger, target and the '
        'group struck; and, since 2026-10-08, how far a charge had gone '
        'and the range it used, for the scale share_of_range_moved',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'StatName, SkillTags, FromAttribute'):
        'a figure read off the attacker with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(Stat), FGameplayTagContainer(), Held'):
        'a figure read off the attacker with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(CrowdControlResistanceStat), FGameplayTagContainer(), Stat'):
        'a figure read off the attacker with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MeleeArcFullCircleStat), SkillTags, 0.0f'):
        "Every Swing Lands' flag, asked as a melee swing picks its targets "
        '(issue #1515); with the tags of the skill, no blow in hand yet',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRisenImps.cpp',
     'FName(UCataclysmRisenImps::RisesStat), FGameplayTagContainer(), 0.0f'):
        "the Ritualist's risen-imp flag, asked of whoever laid a curse on a "
        'creature that has just died (issue #1479); a death is not a skill, so no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmPotions.cpp',
     'FName(ForbiddenStat), FGameplayTagContainer(), 0.0f'):
        "Hard Mode's flag, asked of the drinker before a potion is drunk and by "
        'the boxes on screen (issue #806); a potion is not a skill, so no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmPotions.cpp',
     'FName(KillChargesLessStat), FGameplayTagContainer(), 0.0f'):
        "Recession's share off every kill, asked of the killer as a kill is "
        'credited (issue #806); a potion is not a skill, so no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmPotions.cpp',
     'FName(HealLessPerDrinkStat), FGameplayTagContainer(), 0.0f'):
        "Diminishing Returns' share off each drink, asked of the drinker as a "
        'potion is drunk (issue #806); a potion is not a skill, so no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(DotApplicationRefreshesOthersStat), FGameplayTagContainer(EffectTag), 0.0f'):
        "Plague Doctor's six-piece flag (ruled 2026-10-06), asked of the applier "
        'where a damage over time effect is applied, with the tag of the ailment '
        'applied; whether it holds, not a modifier of a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(CrowdControlHealthCeilingStat), FGameplayTagContainer(), 0.0f'):
        'the crowd control health ceiling (ruled 2026-10-07), asked of the '
        'applier before a stun, a knockdown, a fear or a displacement is '
        "applied; the target's health is read off the target and is not a "
        'condition of the stat, so no target is handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(KnockbackSuppressedStat), FGameplayTagContainer(), 0.0f'):
        "Set Stance's flag, asked of the target of a knockback before it is "
        'moved (issue #1755); whether it holds, not a modifier of a blow',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(UCataclysmRetaliation::BlockedDamageAddedStat), FGameplayTagContainer(), 0.0f'):
        "Spiteful Guard's flag (the War vow options' second slice, V2b, 2026-11-25), asked when a block is noted; "
        "whether it holds, not a modifier of a blow, so no blow and no target are handed over",
    # ETERNAL HUNGER'S CAP AND DECAY ARE NO LONGER ASKED HERE: since the War trees' engine slice E3 (2026-11-27,
    # R14) each takes the largest of its rows (`LargestOfItsRows`), so Open Wounds' 30% beside Eternal Hunger's 100%
    # is 100%, not 130%.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(BloodForBloodReflectPercentStat), FGameplayTagContainer(), 0.0f'):
        "Blood for Blood's share (ruled 2026-11-27), asked for a blow taken; the reflection is not a skill and carries "
        "no tags, and the stat is stated under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(FCataclysmBerserkerStates::DrainPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "Carnage's seconds of Frenzy drain (ruled 2026-11-27), asked at a kill as FCataclysmBerserkerStates::DrainStep "
        "asks it, with no tags",
    # THE WAR TREES' ENGINE SLICES E2 AND E3 (2026-11-27).
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(BerserkingOnEveryMeleeHitStat), SkillTags, 0.0f'):
        "Bloodied's flag, asked where Berserking is spent with the attack's tags; its condition (health below 30%) is "
        "the character's own state",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBerserkerStates.cpp',
     'FName(BerserkingSpendsHalfStat), SkillTags, 0.0f'):
        "Berserker's Rage's flag, the same ask; its condition (a two-handed weapon) is the character's own state",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("crit_chance_past_cap_to_multiplier")), CriticalTags, 0.0f'):
        "Hair Trigger's flag, asked where a hit is priced with the skill's tags; it is stated under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmDamageCalculation::CriticalPenetrationStat), AssetTags, 0.0f, -1.0f, FCataclysmBlowContext(), '
     '-1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(GetOwningActor()), GetOwningActor(), '
     'EnemiesStruckTogether'):
        "Glass Cannon's critical resistance penetration, asked with every fact the critical armour penetration beside "
        "it is asked with",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::BlockedLethalHitSurvivedEverySecondsStat), FGameplayTagContainer(), 0.0f'):
        "The Last Bastion's interval, asked where a lethal blow is saved; no skill is in hand, and the stat is stated "
        "under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::FervourOnBlockedLethalHitSurvivedStat), FGameplayTagContainer(), 0.0f'):
        "The Last Bastion's Fervour, the same ask",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::ImmuneAfterBlockedLethalHitSecondsStat), FGameplayTagContainer(), 0.0f'):
        "The Last Bastion's immunity, the same ask",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::LethalHitSurvivedAboveHealthStat), FGameplayTagContainer(), 0.0f'):
        "Colossus Eternal's save (the War vow options' third slice, second half, V3b, 2026-11-25), asked at a lethal "
        "blow and compared with health before it; the stat is stated under no condition, and a save is not a skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(EldestGadgetCastsEverySkillStat), FGameplayTagContainer(), 0.0f'):
        "Magnum Opus's flag (the War vow options' fourth slice, second half, V4b, 2026-11-25), asked of the player at "
        "each skill use; whether it holds, not a modifier of a blow, and stated under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(BlowToDeviceChancePerDeviceStat), FGameplayTagContainer(), 0.0f'):
        "Lightning Rod's chance for each device (the War vow options' fifth slice, first half, V5a, 2026-11-25), asked "
        "of the player as a blow arrives; the chance is the player's, stated under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRetaliation.cpp',
     'FName(BigHitShareStat), FGameplayTagContainer(), 0.0f'):
        "Absorb and Return's share (V3a, 2026-11-25), asked while retaliation for a big hit is priced; retaliation is "
        "not a skill and carries no tags, and the stat is stated under no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(AttacksCountedAtFullFervourStat), SkillTags, 0.0f'):
        "Unstoppable's next attacks counted as at maximum Fervour (the owner's Berserker tree edit, 2026-12-21), asked "
        "as an attack begun with a full pool strikes; it hands over that attack's tags, so a row may name a kind of it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(OverkillLeechedStat), SkillTags, 0.0f'):
        "Iron Will's share of what a hit dealt past the enemy's life (the owner's Berserker tree edit, 2026-12-21), "
        "asked beside the three leeches with the same tags they are asked with",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(SingleHitCapPercentStat), FGameplayTagContainer(), 0.0f'):
        "Unbreaking's limit on one hit (the owner's Ravager tree edit, 2026-12-21), asked of the character struck, who has "
        "no skill in hand; whether the striker is a Boss is asked beside it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmAbilitySystemComponent::EveryBlowIsCriticalStat), CriticalTags, 0.0f'):
        "Vital Strikes' flag (the owner's Berserker tree edit, 2026-12-21), asked of the dealer as each blow's critical "
        "chance is set, with the blow's own tags as its critical chance is asked",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneFirstSweepDamageStat), SkillTags, UCataclysmDamageCalculation::NormalZoneFirstSweepDamage'):
        "the share a skill's zone deals on its first sweep (issue #1686), "
        "asked where the zone is priced; a zone is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(ClassResourceGenerationStat), FGameplayTagContainer(), NormalClassResourceGeneration'):
        "how fast the class resource is gained (ruled 2026-10-07), asked at "
        "each gain by ClassResourceGainScaled; a generation rate is the "
        "character's and not a skill's, so no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::PersistentAreaDurationStat), SkillTags, UCataclysmDamageCalculation::NormalPersistentAreaDuration'):
        "the share of its stated time a ground zone or a terrain lasts (ruled "
        "2026-10-06), asked where the area is left; an area is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("movement_speed_reduction_suppressed")), FGameplayTagContainer(), Held'):
        "whether nothing may lower the character's speed (the Death trees' "
        "slice C6d2: Unstoppable, Nothing Moves You, Relentless), asked in "
        "IsImmuneTo for Slow as the movement refresh asks it, the attribute "
        "the answer when no row states it; a flag of the character's, so no tags",
    # THE WAR TREES' THREE IMMUNITIES, engine slice E1 (2026-11-27), asked in IsImmuneTo beside immune_to_slow.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("immune_to_crowd_control")), NoTags, 0.0f'):
        "whether the character is immune to all crowd control (Immovable Object), asked in IsImmuneTo with the "
        "character's own state; a flag of the character's, so no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmEnemyMoves::CannotBeMovedStat), NoTags, 0.0f'):
        "whether the character cannot be pulled, pushed or knocked down (Dense Matter, 2026-12-22), asked in IsImmuneTo; a "
        "flag of the character's, so no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("immune_to_stun")), NoTags, 0.0f'):
        "whether the character cannot be stunned (Unbroken, Juggernaut), asked in IsImmuneTo for Stun; no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("immune_to_stagger")), NoTags, 0.0f'):
        "whether the character cannot be staggered (Juggernaut), asked in IsImmuneTo for Stagger; no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("immune_to_slow")), FGameplayTagContainer(), 0.0f'):
        "whether the character cannot be slowed (the Death trees' slice C6d1, "
        "Ringed in Bone), asked in IsImmuneTo for Slow with the character's "
        "own state; a flag of the character's, so no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::OnlyOnePersistentAreaStat), SkillTags, 0.0f'):
        "whether a character may hold only one persistent area (ruled "
        "2026-10-06), asked where an area is left; a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::GroundStarFissuresStat), SkillTags, 0.0f'):
        "how many fissures a Strike's own ground opens in a star (Earthquake's "
        "star, WAR-HAM-H-1, 2026-12-10), asked where the ground is left; a count "
        "of patches, no blow and no target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::GroundStarLengthMetresStat), SkillTags, 0.0f'):
        "how far each of those fissures runs (Earthquake's star, WAR-HAM-H-1, "
        "2026-12-10), asked where the ground is left; a length, no blow and no target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneDamagePerEnemyInsideStat), SkillTags, 0.0f'):
        "how much more a zone's sweep deals for each enemy inside (ruled "
        "2026-10-06), asked where the zone is priced; a zone is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneSlowPercentStat), SkillTags, 0.0f'):
        "the slow a zone lays on those inside (ruled 2026-10-06), asked "
        "where the zone is left; a zone is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(RiderStat), SkillTags, 0.0f'):
        "one of four things a worn row makes a Movement skill do (ruled "
        "2026-10-07): a pull where it arrived, a hit along a charge's path, "
        "a random direction, an explosion at both ends; asked by the "
        "movement skill with its own tags before any blow is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(SecondsStat), SkillTags, 0.0f'):
        "how long the zone a row gives a skill lasts (ruled 2026-10-06), one "
        "of two stats, asked where the zone is left; a zone is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneDamagesItsOwnerStat), SkillTags, 0.0f'):
        "whether a zone also damages the character who left it (the owner's "
        "decision of 2026-10-06), asked where the zone is left; a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneAppliesEffectsToOwnerStat), SkillTags, 0.0f'):
        "whether a zone also lays its effects on the character who left it (the owner's "
        "decision of 2026-10-06), asked where the zone is left; a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(UCataclysmDamageCalculation::AilmentImmunityStat), AppliedTags, 0.0f'):
        "whether the target refuses the ailment being applied (ruled "
        "2026-10-06), asked of the target with the ailment's own tag and the "
        "damage over time parent; a flag, asked before any blow or tick exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneFollowsOwnerPercentStat), SkillTags, 0.0f'):
        "the percent of its owner's walking speed at which a zone follows them "
        "(ruled 2026-10-06), asked where the zone is left; a zone is not a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneStaggersOnEntryStat), SkillTags, 0.0f'):
        "whether a zone staggers whoever enters it (ruled 2026-10-06), asked "
        "where the zone is left; a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmDamageCalculation::ZoneAppliesOwnAilmentStat), SkillTags, 0.0f'):
        "whether a zone lays the ailment of its own damage type (ruled "
        "2026-10-06), asked where the zone is left; a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmSkillSlots::LockedStat), SkillTags, 0.0f'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UCataclysmSkillEffects::KnockdownSecondsStat), SkillTags, 0.0f'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(PullTowardAimMetresStat), SkillTags, 0.0f'):
        "the metres a row drags a skill's landed blow toward its aim (ruled 2026-12-04), asked with the skill's "
        "tags alone: no row conditions it on the target yet, and one that does (DTH-WHP-M-6, only enemies with "
        "Necrosis) must hand the target, distance and stagger over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(MeleeHitsPullToWithinMetresStat), SkillTags, 0.0f'):
        "how near a landed melee blow pulls its target (Overreach, the owner's Ravager tree edit of 2026-12-21), "
        "asked with the skill's tags alone: the row carries no condition on the target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TrapThrownMetresStat), SkillTags, 0.0f'):
        "how far a row throws a skill's trap (WAR-DAG-S-3, ruled 2026-12-09), asked with the skill's tags as "
        "the use places the trap, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(BuffGroundThrownMetresStat), SkillTags, 0.0f'):
        "how far a row throws a self buff's ground, the caster blinking after (WAR-DAG-P-4, accepted 2026-12-10), "
        "asked with the skill's tags as the buff is cast, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("added_health_cost")), SkillTags, FromAttribute'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(MeleeReachMetresStat), SkillTags, 0.0f, -1.0f, FCataclysmBlowContext(), MovedOnFoot'):
        "a strike's own reach, asked with the skill's tags and the metres moved on foot before it (Headlong), before any blow "
        'exists',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(MeleeReachCentimetresStat), SkillTags, 0.0f'):
        "the reach enchantment's centimetres added to the same reach, asked the "
        'same way (issue #2883, D8)',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(MeleeReachMetresStat), Tags, 0.0f'):
        "what shortens a strike's reach, asked with the skill's tags before a gadget, trap or follower casts it "
        "(`SurelyReachesCm`); no metres moved on foot, because none of them moves on foot for the player",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(MeleeReachCentimetresStat), Tags, 0.0f'):
        "the reach enchantment's centimetres added to the same shortening, asked the same way",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(HealthCostSuppressedStat), FGameplayTagContainer(), 0.0f'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(ManaPoolBecomesHealthStat), FGameplayTagContainer(), 0.0f'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TEXT("added_health_cost_of_current")), SkillTags, FromAttribute'):
        "a skill's own cost and shape, asked before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmStacks.cpp',
     'FName(CarnageFromDamageTakenStat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute(Flag)'):
        'how long a stack lasts and how many may be held, read off the '
        'character',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmStacks.cpp',
     'FName(CarnageHasNoMaximumStat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute(Flag)'):
        'how long a stack lasts and how many may be held, read off the '
        'character',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmStacks.cpp',
     'FName(CarnageStackSecondsStat), FGameplayTagContainer(), 0.0f'):
        'how long a stack lasts and how many may be held, read off the '
        'character',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmStigmata.cpp',
     'FName(SelfBurnStat), FGameplayTagContainer(EffectTag), 0.0f'):
        "a switch read off the character that laid a burn, with the burn's "
        'own tag and no blow, target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmDamageCalculation::MeleeEvasionSuppressedStat), AssetTags, Swinging->GetNumericAttribute(Suppressed)'):
        'a defender reading with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageCalculation.cpp',
     'FName(HitEvasionSuppressedStat), HitTags, 0.0f'):
        "a switch read off a hit's instigator with the hit's tags, for "
        '"Your hits cannot be evaded" (2026-12-16), as the melee keystone '
        "beside it is; asked while the blow is assembled, before any blow "
        'context exists',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("penetration")), AssetTags, Offence->GetPenetration(), -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(GetOwningActor()), GetOwningActor()'):
        'resistance penetration, handed the character struck, the distance '
        'to it and its stagger since issue #1833, so a first-hit row can '
        'ask whether the enemy has been struck. This entry said "a defender '
        'reading with no blow in hand" until then, which was never so: it '
        'is the attacker\'s reading, made while the blow resolves',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(SharedBloodStat), FGameplayTagContainer(), 0.0f'):
        "Shared Blood's share, asked of a minion's summoner in the minion's "
        'regeneration step with no blow, target or skill in hand',
    ('game/Source/Cataclysm/Items/CataclysmEquipmentComponent.cpp',
     'FName(BothHandsFullStat), FGameplayTagContainer(), 0.0f'):
        "Both Hands Full's flag, asked of the wearer when a weapon is put on "
        'and after its passive allocation changes; no blow or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFollowThrough.cpp',
     'FName(UCataclysmFollowThrough::EverySecondsStat), FGameplayTagContainer(), 0.0f'):
        "Follow Through's interval, asked of the killer after a kill and before "
        'its repeat; a clock, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(NowhereToRunMetresStat), FGameplayTagContainer(), 0.0f'):
        "Nowhere to Run's radius, asked of the holder in its step; a radius, "
        'not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(UCataclysmDebuffs::NowhereToRunMetresStat), FGameplayTagContainer(), 0.0f'):
        "Nowhere to Run's radius as a no-decay radius, asked in each class's "
        'decay step with no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmShoulderThrough.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "Shoulder Through's switch, asked of the walker every frame it walks, "
        'before any enemy is found; whether it is held, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmChorus.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "Chorus's switch, asked of the caster after each landed skill hit; "
        'whether it is held, not a modifier of that hit',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSecondSelf.cpp',
     'Held, FGameplayTagContainer(), 0.0f'):
        "A Second Self's switch, asked of the commander in its regeneration "
        'step, at a thrall taken, at an explosion and for the label; whether '
        'it is held, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(MitigatedAddedCapStat), FGameplayTagContainer(), 0.0f'):
        "Nothing Wasted's cap, asked of the holder as damage is stored and as "
        'a melee hit spends it; a share of the hit, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(ShieldAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f'):
        "the cap of the store of what the energy shield absorbed, asked of the "
        'wearer as it is stored and as the next attack spends it; a share of '
        'the hit, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(SpellAbsorbedAddedCapStat), FGameplayTagContainer(), 0.0f'):
        "the cap of the store of absorbed spell damage, asked of the wearer as "
        'it is stored and as the next attack spends it; a share of the hit, '
        'not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(OverhealAbsorbCapStat), FGameplayTagContainer(), 0.0f'):
        "the most the temporary absorb can hold from overheal (ruled "
        "2026-10-07), asked of the healed character by OverhealAbsorbCapPercent "
        "where a heal of health did not all fit and where the barrier's limit is "
        "worked out; a heal is not a skill and has no target, so no tags and no "
        "state",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmLeech.cpp',
     'FName(PayoutRateStat), FGameplayTagContainer(), NormalPayoutRate'):
        "how fast a payment of leech arrives (ruled 2026-10-07), asked of the "
        "leecher by PayoutSecondsFor where a payment is made; the rate is the "
        "character's and a retaliation has no skill, so no tags and no state",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeLineMetresStat), SkillTags, 0.0f'):
        "how long a strike's line is (WAR-SW-H-1, accepted 2026-12-11), "
        "asked before each swing with the strike's tags; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileRecastGoesToItStat), SkillTags, 0.0f'):
        "whether a press while a use's one projectile is out takes the "
        "thrower to it (Wraith Knife's skill enchantment, DTH-DAG-S-2, "
        "2026-12-14), asked at the press with the skill's tags; no blow in "
        "hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileStaysSecondsStat), SkillTags, 0.0f'):
        "how long a use's one projectile stands where it stopped (Soul "
        "Lance's skill enchantment, DTH-SPR-S-1, 2026-12-14), asked when it "
        "stops with the skill's tags; its blows are over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSplintersAtEndStat), SkillTags, 0.0f'):
        "how many shards a projectile splinters into where it ends (Marrow "
        "Lance's skill enchantment, DTH-STF-H-3, 2026-12-14), asked when the "
        "skill fires with its tags; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSplinterDamageStat), SkillTags, 100.0f'):
        "the share of a projectile's damage each of its shards deals "
        "(DTH-STF-H-3, 2026-12-14), asked when the skill fires with its tags; "
        "no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileBreakBouncesStat), SkillTags, 0.0f'):
        "how many times a projectile's break bounces on to break again "
        "(Nightshade's skill enchantment, DTH-FST-S-2, 2026-12-14), asked "
        "when the skill fires with its tags; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileBreakBounceMetresStat), SkillTags, 0.0f'):
        "how far each bounce of a projectile's break may go (DTH-FST-S-2, "
        "2026-12-14), asked when the skill fires with its tags; no blow in "
        "hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeRollsOutAsARingStat), SkillTags, 0.0f'):
        "whether a strike rolls out as a travelling ring (Requiem's skill "
        "enchantment, DTH-WND-U-2, 2026-12-14), asked before the swing with "
        "the strike's tags; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikePullsYouToFarthestStat), SkillTags, 0.0f'):
        "whether a strike moves its user to the farthest enemy it struck "
        "(Soul Lash's skill enchantment, DTH-WHP-H-2, 2026-12-14), asked "
        "before the swing's blows with the strike's tags; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeThrownReturnsStat), SkillTags, 0.0f'):
        "whether a thrown strike comes back to its thrower (Gravebell's skill "
        "enchantment, DTH-GS-H-2, 2026-12-14), asked before the throw with "
        "the strike's tags; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeWaveMetresStat), SkillTags, 0.0f'):
        "how far a strike's wave goes on through its arc (Grim Swath's skill "
        "enchantment, DTH-GAX-H-3, 2026-12-14), asked after the swing with "
        "the strike's tags; the wave's blows come later",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeWaveDamagePercentStat), SkillTags, 0.0f'):
        "the share of the swing's figure a strike's wave strikes for "
        "(DTH-GAX-H-3, 2026-12-14), asked after the swing with the strike's "
        "tags; the wave's blows come later",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeDealtByMinionMetresStat), SkillTags, 0.0f'):
        "how near a minion must stand to deal its user's strike (Mercy "
        "Stroke's skill enchantment, DTH-SW-H-3, 2026-12-14), asked before "
        "the swing with the strike's tags; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSoulReturnsStat), SkillTags, 0.0f'):
        "whether a buried weapon returns to its thrower when nobody is in "
        "reach (Hungering Soul's skill enchantment, DTH-WND-H-4, "
        "2026-12-14), asked when the throw finishes with the skill's tags; "
        "no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeTurnsCarryYouMetresStat), SkillTags, 0.0f'):
        "how far each swing of a strike carries its user toward the nearest "
        "enemy (Pyroclasm's skill enchantment, DEM-GAX-U-5, 2026-12-14), "
        "asked after the swing with the strike's tags; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeThrownMetresStat), SkillTags, 0.0f'):
        "how far a strike a row throws flies (WAR-SHD-H-1, ruled "
        "2026-12-09), asked before each swing with the strike's tags; no "
        "blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(UCataclysmProjectileSkill::ProjectileBouncesStat), SkillTags, 0.0f'):
        "the ricochets a row gives a thrown strike (WAR-SHD-H-1, ruled "
        "2026-12-09), asked with the strike's tags as it throws, before "
        "any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeArcAtLeastDegreesStat), Tags, 0.0f'):
        "whether a row makes a strike a full circle, whose radius area of effect "
        "then enlarges (ruled 2026-12-23), asked before the strike picks its "
        "targets; with the tags of the skill, and no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MeleeArcFullCircleStat), Tags, 0.0f'):
        "the same question of the rows that make every melee swing a full "
        "circle; with the tags of the skill, and no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(UCataclysmShapeParamRows::ProjectileLobbedRadiusMetresStat), SkillTags, 0.0f'):
        "whether a row makes a shot burst where it lands, an area although the "
        "skill lacks the tag (2026-12-23); with the tags of the skill, before "
        "any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeArcAtLeastDegreesStat), SkillTags, 0.0f'):
        "the least width of a strike's arc (ruled 2026-10-07), asked as a "
        "strike picks its targets; with the tags of the skill, which carry "
        "its slot, and no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(UCataclysmSkillEffects::StaggerRootSecondsStat), FGameplayTagContainer(), 0.0f'):
        "the seconds a staggered enemy is rooted (ruled 2026-10-07), asked of "
        "the staggering character once its stagger has landed; a stagger is "
        "not a skill and carries no tags, as the stagger stats beside it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(RendPercentStat), FGameplayTagContainer(), 0.0f'):
        "Rendering Blows' share, asked of the striker as a count of landed "
        'melee hits is kept; a flag-like value, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(RendSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Rendering Blows' seconds, asked of the striker on the third landed "
        'melee hit; a duration, not a blow modifier',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(SkillChargesBonusStat), SkillTags, 0.0f'):
        "a skill's added charges (issue #1833), asked with the tags of the "
        'skill so a row scoped to a slot reaches only that slot, before any '
        'blow exists; the boss clock one row reads is kept on this ability '
        'system and needs nothing handed over',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(GroundDownMetresStat), FGameplayTagContainer(), 0.0f'):
        "Ground Down's radius, read in a regeneration step with no blow, "
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(GroundDownPercentPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "Ground Down's share of a creature's speeds for each second it stays, "
        'read in the same step',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(GroundDownMostPercentStat), FGameplayTagContainer(), 0.0f'):
        "the most Ground Down slows a creature by, read in the same step",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(AppliedHeldWithinMetresStat), FGameplayTagContainer(), 0.0f'):
        "No Second Wind's radius, read in a regeneration step with no blow, "
        'target or skill in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(HealthRecoveredOnlyFromLeechStat), FGameplayTagContainer(), 0.0f'):
        "'You recover health only through leech', a flag asked in TopUp, where a heal has no skill or blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(HealingReceivedOverTimeStat), FGameplayTagContainer(), 0.0f'):
        "'Healing you receive arrives over 4 seconds', a flag asked in TopUp, where a heal has no skill or blow in "
        'hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRegeneration.cpp',
     'FName(EnergyShieldProtectsManaStat), FGameplayTagContainer(), 0.0f'):
        "'Your energy shield protects your mana', a flag about the character, asked for a blow, a cost and a drain "
        'alike',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(Flag), FGameplayTagContainer(), 0.0f'):
        'the flags that make the movement skill or the ultimate use itself when '
        'ready, asked once a frame by the controller about the character and '
        'not about one skill',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(CostPaidFromHealthStat), FGameplayTagContainer(), 0.0f'):
        'the flag that moves a cost onto health, asked when the pool that pays '
        'is chosen, which is a question about the character and not one skill',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(CostPaidFromHealthWhenShortStat), FGameplayTagContainer(), 0.0f'):
        'the health paid for each mana when mana is short, asked when a cost is '
        'weighed against the pools, which is a question about the character '
        'and not about one skill',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'WardStat, FGameplayTagContainer(), 0.0f'):
        "Sacrificial Ward's interval, a flag read off the defender when a blow "
        'would break its energy shield, with no skill of its own in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::ImmuneAfterLethalHitSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Nothing Stops It's no-damage seconds, read off the defender once a "
        'lethal hit is survived',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("armor_penetration")), AssetTags, Offence->GetArmorPenetration(), -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(GetOwningActor()), GetOwningActor(), EnemiesStruckTogether'):
        'armour penetration, handed the whole blow since issue #1992: '
        'the character struck, the distance to it, its stagger and '
        'the count of enemies struck together',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmDamageCalculation::CriticalArmorPenetrationStat), AssetTags, 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(GetOwningActor()), GetOwningActor(), EnemiesStruckTogether'):
        'the share of armour a critical strike ignores, issue #1833, handed '
        'the same blow as armour penetration beside it',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(ManaCostAsMaximumManaPercentStat), SkillTagsForStats(), 0.0f'):
        "a share of the maximum mana added to a skill's cost, issue #1833, "
        "with the skill's tags and no blow, as the cost it is added to",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("crit_chance")), CriticalTags, Offence->GetCritChance(), -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered( GetOwningActor()), GetOwningActor()'):
        'a critical strike stat, handed the whole blow since issue '
        '#1992: the character struck (issue #1982), the distance to '
        'it and its stagger',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("crit_multiplier")), CriticalTags, Offence->GetCritMultiplier(), -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered( GetOwningActor()), GetOwningActor()'):
        'a critical strike stat, handed the whole blow since issue '
        '#1992: the character struck (issue #1982), the distance to '
        'it and its stagger',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UCataclysmDamageCalculation::NonCriticalDamageStat), CriticalTags, UCataclysmDamageCalculation::NormalNonCriticalDamage, -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(GetOwningActor()), GetOwningActor()'):
        'the share a hit keeps when its critical roll fails, asked on '
        'the same terms as the critical multiplier beside it (issue #1686)',
    ('game/Source/Cataclysm/Character/CataclysmPlayerCharacter.cpp',
     'FName(TEXT("movement_speed")), FGameplayTagContainer(), FromAttribute'):
        'a character sheet reading, which has no skill or target in '
        'hand at all',
    ('game/Source/Cataclysm/Character/CataclysmPlayerCharacter.cpp',
     'FName(MovementSpeedReductionSuppressedStat), FGameplayTagContainer(), AbilitySystem->GetNumericAttribute( UCataclysmCombatAttributeSet:: GetMovementSpeedReductionSuppressedAttribute())'):
        'a character sheet reading, which has no skill or target in '
        'hand at all',
    ('game/Source/Cataclysm/Interface/CataclysmSkillBar.cpp',
     'FName(UCataclysmSkillSlots::LockedStat), Skill->SkillTags, 0.0f'):
        'what the skill bar shows, which has no blow in hand',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSplitCountStat), SkillTags, 0.0f'):
        "the swords a row splits each of a projectile skill's shots into "
        "(Skirmish's skill enchantment, WAR-SW-S-7, 2026-12-09), asked with "
        "the skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSeeksCursedMetresStat), SkillTags, 0.0f'):
        "how far a row lets each of a projectile skill's shots seek a cursed "
        "enemy (Malefice's skill enchantment, DEM-WND-H-6, 2026-12-09), asked "
        "with the skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileReturnDamagePercentStat), SkillTags, 0.0f'):
        "the share a returning shot strikes for on its way back (Thrown "
        "Axe's skill enchantment, WAR-AXE-S-1, 2026-12-12), asked with the "
        "skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileMoreDamagePerEnemyPiercedStat), SkillTags, 0.0f'):
        "the more a shot deals for each enemy it has already run through "
        "(Skewer's skill enchantment, DEM-SPR-S-1, 2026-12-14), asked with the "
        "skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileLandsAtAimStat), SkillTags, 0.0f'):
        "whether a straight shot ends at the aim rather than a whole range out "
        "(Spinning Axe's skill enchantment, WAR-GAX-S-5, 2026-12-14), asked "
        "with the skill's tags at the press and the release; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileLandsWhereCastAfterSecondsStat), SkillTags, 0.0f'):
        "the seconds after which a shot fired straight up comes down where its "
        "caster stood (Artillery Strike's skill enchantment, WAR-2HXB-U-5, "
        "2026-12-14), asked with the skill's tags at the press; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ThrowDoesNotDisarmStat), SkillTags, 0.0f'):
        "whether a thrown weapon that embeds stays in the hand (Sundering "
        "Throw's skill enchantment, WAR-GS-S-3, 2026-12-14), asked with the "
        "skill's tags where the throw ends; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(GadgetSkillsNeverWaitStat), Skill->SkillTags, 0.0f'):
        "whether a skill that places a gadget may begin while another skill is "
        "in use (Field Engineer at 4 points, the Saboteur tree edit, "
        "2026-12-21), asked with the pressed skill's tags as its key is "
        "pressed; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(CastDelayDoesNotHoldStat), SkillTags, 0.0f'):
        "whether a cast that holds its caster through its delay frees the "
        "caster (Worldbreaker's skill enchantment, WAR-HAM-U-3, 2026-12-14), "
        "asked with the skill's tags at a press and by the movement gate; no "
        "blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(KnockbackTowardAimDegreesStat), SkillTags, 0.0f'):
        "how far a knockback may turn toward the aim (Haymaker's skill "
        "enchantment, WAR-FST-H-4, 2026-12-14), asked with the skill's tags "
        "as the shove is laid, for the shove's direction only",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeCastAtAimMetresStat), SkillTags, 0.0f'):
        "how far a strike may be driven toward the aim (Warlord's Decree's "
        "skill enchantment, WAR-GS-U-3, 2026-12-14), asked with the skill's "
        "tags at the press; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffLeapsMetresStat), SkillTags, 0.0f'):
        "how far a self buff leaps its caster toward the aim before it is "
        "granted (Unbroken's skill enchantment, DEM-GS-P-6, 2026-12-14), "
        "asked with the skill's tags at the cast; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeThrowsBeyondReachMetresStat), SkillTags, 0.0f'):
        "how far beyond a swing's reach a blade may be thrown (Bladestorm's "
        "skill enchantment, WAR-SW-U-1, 2026-12-18), asked with the skill's "
        "tags after each swing; the blade's own hit is priced when it lands",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DebuffTiesToNearestMetresStat), SkillTags, 0.0f'):
        "how near another enemy must be to a cursed one to be tied to it "
        "(Entangle's skill enchantment, WAR-WHP-P-3, 2026-12-18), asked with "
        "the skill's tags as the curse lands, before anything is laid",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DebuffSignedOnWithinMetresStat), SkillTags, 0.0f'):
        "how near its target another enemy must be to be signed on too "
        "(Death Warrant's skill enchantment, DTH-SW-S-2, 2026-12-19), asked "
        "with the skill's tags as the targets are chosen, before anything is laid",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(Stat), Tags, 0.0f'):
        "a self buff's code-built row stat, asked by `SelfBuffRowStat` with the "
        "skill's own tags: how far Hemlock may be set on an enemy (DTH-FST-P-3), "
        "how far Death Grip's blows throw and what a thrown enemy takes from "
        "a wall (DTH-WHP-P-6), 2026-12-19; read at the cast or as a blow "
        "lands, and the wall's impact is priced by its own hit",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonReleasedByYourHitsStat), SkillTags, 0.0f'):
        "whether a summon's wisps are let out by its caster's hits instead of "
        "its timer (Grave Mouth's skill enchantment, DTH-STF-S-6, 2026-12-19), "
        "asked with the skill's tags as the use opens; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(AuraBecomesOneCallStat), SkillTags, 0.0f'):
        "whether an aura is one call instead of a ring that lasts (Grave "
        "Muster's skill enchantment, DTH-GS-P-6, 2026-12-19), asked with the "
        "skill's tags as the use opens; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementArrivalBringsAMinionStat), SkillTags, 0.0f'):
        "whether each arrival of a flicker puts one of the caster's minions "
        "beside the enemy it struck (Danse Macabre's skill enchantment, "
        "DTH-SW-U-4, 2026-12-19), asked with the skill's tags after the "
        "arrival's strike has landed; it moves a minion and prices nothing",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonChargesFarthestWithinMetresStat), SkillTags, 0.0f'):
        "how far from where they rose a summon's minions look for the farthest "
        "enemy to charge (Barrow Guard's skill enchantment, DTH-GS-U-4, "
        "2026-12-19), asked with the skill's tags once the press has raised "
        "them and its burst has gone off; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonPassesThroughEnemiesStat), SkillTags, 0.0f'):
        "whether a summon's minions pass through enemies instead of stopping "
        "at one (Wailing Host's skill enchantment, DTH-GS-S-5, 2026-12-19), "
        "asked with the skill's tags once the press has raised them; no blow "
        "exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeHaulsOneAtATimeSecondsStat), SkillTags, 0.0f'):
        "the seconds over which a strike takes its catch one at a time, "
        "nearest first (Last Toll's skill enchantment, DTH-WHP-U-4, "
        "2026-12-19), asked with the strike's tags once the swing has found "
        "its catch and before any blow is struck; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWoundBurst.cpp',
     'FName(BurstOpensTheWoundStat), Skill->SkillTags, 0.0f'):
        "whether a wound's burst opens the same wound on each enemy it "
        "strikes (Gravetouch's skill enchantment, DTH-FST-H-1, 2026-12-19), "
        "asked of the caster with the bursting skill's tags as the wounded "
        "creature dies, before the burst's blows; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonRisesAtEnemiesPinSecondsStat), SkillTags, 0.0f'):
        "how long an enemy a minion rises beside is pinned (Shallow Graves' "
        "skill enchantment, DTH-GAX-S-3, 2026-12-18), asked with the skill's "
        "tags as the use raises; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonJoinedByALineCripplePercentStat), SkillTags, 0.0f'):
        "how much the line joining a summon's minions Cripples (Bone Choir's "
        "skill enchantment, DTH-STF-U-4, 2026-12-19), asked with the skill's "
        "tags as the use raises; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(AuraStandsAroundPermanentMinionStat), SkillTags, 0.0f'):
        "whether an aura stands around its caster's nearest permanent minion "
        "(Pall of Ending's skill enchantment, DTH-ALL-A-4, 2026-12-19), asked "
        "with the skill's tags as the ring chooses its centre; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MinionsReplicateYourAurasStat), SkillTags, 0.0f'):
        "whether every follower carries a ring of the aura (Hive Mind, the "
        "owner's Ritualist tree edit of 2026-12-20), asked with the skill's "
        "tags at each pulse before any blow is dealt",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffRingOnAimedEnemyMetresStat), SkillTags, 0.0f'):
        "how far a ring of traps may be centred on the enemy nearest the aim "
        "(Death by a Thousand Cuts' skill enchantment, WAR-DAG-U-7, "
        "2026-12-14), asked with the skill's tags as the ring is laid; no "
        "blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileRackFollowsAimStat), SkillTags, 0.0f'):
        "how fast a scattered rack's mark follows the aim (Artillery "
        "Barrage's skill enchantment, WAR-XB-U-1, 2026-12-14), asked with the "
        "skill's tags before a throw; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileRackBurstsTwicePercentStat), SkillTags, 0.0f'):
        "the share a scattered rack's throw strikes for again in place of its "
        "mine (Artillery Barrage's skill enchantment, WAR-XB-U-3, "
        "2026-12-14), asked with the skill's tags before a throw; no blow "
        "exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(TauntConeMetresStat), SkillTags, 0.0f'):
        "how far the cone a self buff's taunt searches reaches (Warcry's "
        "skill enchantment, WAR-HAM-P-2, 2026-12-12), asked with the skill's "
        "tags at the cast; a taunt deals no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(TauntConeDegreesStat), SkillTags, 0.0f'):
        "how wide the cone a self buff's taunt searches is (Warcry's skill "
        "enchantment, WAR-HAM-P-2, 2026-12-12), asked with the skill's tags "
        "at the cast; a taunt deals no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileHooksFurthestStat), SkillTags, 0.0f'):
        "whether each shot strikes only the farthest enemy toward the aim "
        "(Gallows Chain's skill enchantment, DTH-WHP-S-7, 2026-12-12), asked "
        "with the skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileGlancesBetweenFirstTwoStat), SkillTags, 0.0f'):
        "whether each shot glances between the first two enemies it strikes "
        "(Carom's skill enchantment, DEM-AXE-H-3, 2026-12-12), asked with the "
        "skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileCarriesYouStat), SkillTags, 0.0f'):
        "whether a shot carries its caster with it and does not come back "
        "(Emberhurl's skill enchantment, DEM-GAX-S-1, 2026-12-14), asked with "
        "the skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(PlantedWeaponRecallStrikesTheLineStat), SkillTags, 0.0f'):
        "whether pulling a planted greatsword free strikes every enemy on the "
        "line back to the hand (Buried Fire's skill enchantment, DEM-GS-S-2, "
        "2026-12-18), asked with the skill's tags before the eruption's blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileCastThroughCommandedStat), SkillTags, 0.0f'):
        "whether a shot is cast from the commanded creature nearest the aim "
        "(Compel's skill enchantment, DEM-STF-H-6, 2026-12-18), asked with the "
        "skill's tags at the press, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(TerrainThicketLineMetresStat), SkillTags, 0.0f'):
        "how long a strike's round terrain runs as a line the way its caster "
        "faces (Thicket's skill enchantment, DEM-SPR-U-5, 2026-12-18), asked "
        "with the skill's tags as the terrain is laid",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementFissureMetresStat), SkillTags, 0.0f'):
        "how far a leap's fissure runs on from where it landed (Pale Vault's "
        "skill enchantment, DTH-SPR-M-5, 2026-12-19), asked with the skill's "
        "tags once the leap has landed",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementTrapsBesidePassedEnemiesStat), SkillTags, 0.0f'):
        "how many traps a blink leaves beside the enemies it passed (Vanishing "
        "Trap's skill enchantment, WAR-DAG-M-6, 2026-12-19), asked with the "
        "skill's tags once the move is made; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DeployablePressAgainRecallsStat), SkillTags, 0.0f'):
        "whether a second press of a placing skill recalls its gadgets (Iron "
        "Fortress's skill enchantment, WAR-SPR-U-6, 2026-12-19), asked with the "
        "skill's tags as it places and as the key is pressed; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffPressAgainBlowPercentPerSecondStat), SkillTags, 0.0f'):
        "the percent a second press of a running buff strikes for each second "
        "left (Battle Rage's skill enchantment, WAR-AXE-P-6, 2026-12-19), "
        "asked with the skill's tags before the blow it sizes exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeFinalHitReachesStruckMetresStat), SkillTags, 0.0f'):
        "how far a spin's final hit reaches the enemies the spin struck "
        "(Annihilator's skill enchantment, WAR-GAX-U-5, 2026-12-19), asked "
        "with the skill's tags as targets are chosen, before any blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(GroundSweepsForwardMetresStat), SkillTags, 0.0f'):
        "how far a shot's ground travels away from the user (Suppressing "
        "Fire's skill enchantment, WAR-XB-P-4, 2026-12-19), asked with the "
        "skill's tags as the ground is left; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeRecallsTheThrownAxeMetresStat), SkillTags, 0.0f'):
        "how far a strike recalls its weapon's thrown axe from (Sundering "
        "Arc's skill enchantment, WAR-GAX-H-1, 2026-12-19), asked with the "
        "skill's tags at the press, before the swing it sizes exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffStoreSpreadOverHitsStat), SkillTags, 0.0f'):
        "how many hits a buff's store of blocked damage is paid over (Braced "
        "Guard's skill enchantment, WAR-SHD-P-2, 2026-12-19), asked with the "
        "buff's tags as a block fills the store; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffStaggerShockwaveMetresStat), SkillTags, 0.0f'):
        "how far a buff's shockwave reaches when it turns a stagger into its "
        "bonus (Iron Skin's skill enchantment, WAR-FST-P-1, 2026-12-19), asked "
        "with the buff's tags; the shockwave deals no damage",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffLastsUntilYouMoveStat), SkillTags, 0.0f'):
        "whether a buff lasts until its caster moves (Fortify's skill "
        "enchantment, WAR-2HXB-P-4, 2026-12-19), asked with the buff's tags "
        "at the press and as it is committed; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeSpinLeftWhereCastStat), SkillTags, 0.0f'):
        "whether a spinning strike is left where it was cast (Whirlwind of "
        "Steel's skill enchantment, WAR-WHP-U-6, 2026-12-19), asked with the "
        "skill's tags at the press, before any swing exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffMeleeHitsChainMetresStat), SkillTags, 0.0f'):
        "how far from the struck enemy a melee hit chains while a buff runs "
        "(Unchained Fury's skill enchantment, WAR-FST-U-1, 2026-12-19), "
        "asked with the buff's tags; the hit that chains is another skill's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffPlantedAsBannerMetresStat), SkillTags, 0.0f'):
        "how far a buff planted as a banner reaches (War Shout's skill "
        "enchantment, WAR-GS-P-2, 2026-12-19), asked with the buff's tags at "
        "the press; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(AuraStrikesMostArmouredPercentStat), SkillTags, 0.0f'):
        "what an aura's strike on its most armoured enemy deals (Blood and "
        "Iron's skill enchantment, WAR-ALL-A-2, 2026-12-19), asked with the "
        "aura's tags before the strike's blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(WallBendsIntoHalfRingMetresStat), SkillTags, 0.0f'):
        "how long a wall bent into a half ring is (Shield Wall's skill "
        "enchantment, WAR-SHD-S-3, 2026-12-19), asked with the skill's tags "
        "as the wall is raised; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffRearHitsAfterMovingSecondsStat), SkillTags, 0.0f'):
        "for how long after a movement skill a hit counts as from behind "
        "while a buff runs (Slipstream's skill enchantment, DEM-DAG-P-2, "
        "2026-12-21), asked with the buff's tags; the hit is another skill's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffGadgetsVolleyMetresStat), SkillTags, 0.0f'):
        "how near a gadget must stand to fire a volley at a buff's cast "
        "(Phalanx Stance's skill enchantment, WAR-SPR-P-1, 2026-12-21), "
        "asked with the buff's tags at the press; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DebuffPassesToMoreEnemiesStat), SkillTags, 0.0f'):
        "how many more enemies a curse passes to (Whisper of Madness's skill "
        "enchantment, DEM-WND-S-1, 2026-12-21), asked with the skill's tags "
        "as the curse is laid; a curse deals no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(GathersAtAimWithinMetresStat), SkillTags, 0.0f'):
        "how far away a strike may gather what it catches (The Gathering's "
        "skill enchantment, DEM-WHP-U-2, 2026-12-21), asked with the skill's "
        "tags after the blow has landed, for where the target is put",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffThirdBurningHitConsumesStat), SkillTags, 0.0f'):
        "how much more every third hit on a burning enemy deals while a buff "
        "runs (Ashen Edge's skill enchantment, DEM-SW-P-1, 2026-12-21), "
        "asked with the buff's tags; the hit is another skill's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffKillsAddSecondsNotFervourStat), SkillTags, 0.0f'):
        "how long a kill adds to a running buff in place of its Fervour (Cold "
        "Blood's skill enchantment, DTH-SW-P-4, 2026-12-21), asked with the "
        "buff's tags after the kill; the blow that killed is another skill's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(BuffEndQuickShortGripSecondsStat), SkillTags, 0.0f'):
        "how long the grip is short after a buff ends (Grim Reach's skill "
        "enchantment, DTH-SPR-P-4, 2026-12-21), asked with the buff's tags as "
        "it ends; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(UCataclysmSummonSkill::SummonReserveSharedWithStat), SkillTags, 0.0f'):
        "how many more minions share the Fervour one would reserve (Exhume's "
        "skill enchantment, DTH-GAX-U-3, 2026-12-21), asked with the summon "
        "skill's tags whenever its reserve is; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DebuffBurnTicksSplashPercentStat), HexTags, 0.0f'):
        "how much of a burn tick on a hexed enemy splashes (Hex of Cinders' "
        "skill enchantment, DEM-WND-P-6, 2026-12-21), asked with the hex's "
        "tags; the tick is a burn's and no blow of the hex's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeCracksBackPercentStat), SkillTags, 0.0f'):
        "the share of a swing's blow the enemies straight behind are struck "
        "for (Searing Lash's skill enchantment, DEM-WHP-H-5, 2026-12-21), "
        "asked with the skill's tags where the swing searches, before any "
        "blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeTearsOutOfPinnedPercentStat), SkillTags, 0.0f'):
        "the weapon damage a spear torn out of a pinned enemy deals (Impale's "
        "skill enchantment, DEM-SPR-H-4, 2026-12-21), asked with the skill's "
        "tags before the swing's blow; it is the tear's own figure, and each "
        "enemy the tear strikes is priced by `ApplyHit`",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeOntoOneArmouredPercentPerOtherStat), SkillTags, 0.0f'):
        "how much more a swing turned onto one heavily armoured enemy deals it "
        "for each of the others (Sundering Arc's skill enchantment, "
        "WAR-GAX-H-6, 2026-12-21), asked with the skill's tags once the swing "
        "knows whom it would strike, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeMoreToTheDownedPercentStat), SkillTags, 0.0f'):
        "how much more a blow deals an enemy that is knocked down, once a "
        "knockdown (Molten Crush's skill enchantment, DEM-HAM-H-5, "
        "2026-12-21), asked with the skill's tags; who is on the floor is "
        "asked of the enemy by the caller, and a crush no worn row changes "
        "never asks",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeKeepsDownLongerSecondsStat), SkillTags, 0.0f'):
        "for how much longer a swing keeps an enemy down that is knocked down "
        "(the same enchantment), asked with the skill's tags before the "
        "swing's blows; it is a time and no blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TrapCutsEachForSecondsStat), SkillTags, 0.0f'):
        "for how many seconds the trap a skill places stands for each enemy "
        "once, and whether it stands so at all (Gut Wire's skill enchantment, "
        "WAR-DAG-H-2, 2026-12-21), asked with the skill's tags as the trap is "
        "placed, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeWoundBurstsPercentStat), SkillTags, 0.0f'):
        "the percent of a stab that the wound it leaves bursts for (Emberpierce's "
        "skill enchantment, DEM-DAG-H-1, 2026-12-21), asked with the skill's tags "
        "as the wound is left; the burst is the stab's own figure times it, and "
        "each enemy it strikes is priced by `ApplyHit`",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeWoundBurstMetresStat), SkillTags, 0.0f'):
        "how far round the wounded enemy that burst reaches (the same "
        "enchantment), asked with the skill's tags as the wound is left; a "
        "distance and no blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeFromOwnGroundMetresStat), SkillTags, 0.0f'):
        "how near a strike's own ground must lie for the strike to be swung from "
        "it as well (Molten Cleave's skill enchantment, DEM-GAX-H-6, 2026-12-21), "
        "asked with the skill's tags as the swing searches, before any blow "
        "exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeFromOwnGroundPercentStat), SkillTags, 0.0f'):
        "what share of the swing's figure strikes whoever only those swings "
        "reach (the same enchantment), asked with the skill's tags as the swing "
        "searches; the blow itself is priced by `ApplyHit`",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeCarriesYouToLastStrikerMetresStat), SkillTags, 0.0f'):
        "how far away the enemy that last hit the user may stand for a strike to "
        "go to it (Searing Hook's skill enchantment, DEM-FST-H-1, 2026-12-21), "
        "asked with the skill's tags at the press, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeMovesNecrosisMetresStat), SkillTags, 0.0f'):
        "how far a lash looks for another enemy to lay a Necrosis on that it "
        "tears out of the first it strikes (Soul Lash's skill enchantment, "
        "DTH-WHP-H-7, 2026-12-21), asked with the skill's tags; a distance and no "
        "blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(HoldWalkSpeedPercentStat), SkillTags, 0.0f'):
        "the share of its walking speed a player walks at while it holds a swing "
        "(Backswing's skill enchantment, DEM-GS-H-2, 2026-12-21), asked with the "
        "skill's tags; a speed and no blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileArcsOnToStat), SkillTags, 0.0f'):
        "how many more enemies a landed lance goes on to (Compel's skill "
        "enchantment, DEM-STF-H-2, 2026-12-21), asked with the skill's tags; a "
        "count and no blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileArcsOnMetresStat), SkillTags, 0.0f'):
        "how far each of those steps reaches (Compel's skill enchantment, "
        "DEM-STF-H-2, 2026-12-21), asked with the skill's tags; a distance and no "
        "blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(DetonatedMinionsLanceMetresStat), SkillTags, 0.0f'):
        "how long a lance each minion the skill detonates drives (Marrow Lance's "
        "skill enchantment, DTH-STF-H-1, 2026-12-21), asked with the skill's tags; "
        "a distance and no blow's figure",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(CashInDealtToStruckPercentStat), SkillTags, 0.0f'):
        "the share of a cash-in the enemy struck loses as well (Quietus's "
        "skill enchantment, DTH-FST-U-1, 2026-12-21), asked with the skill's "
        "tags after the cash-in; a share of damage already dealt, so nothing "
        "of a blow raises it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileFiredFromAGadgetStat), SkillTags, 0.0f'):
        "whether a projectile skill leaves the player's gadget nearest the "
        "aim (Armor Piercing Bolt's skill enchantment, WAR-XB-H-8, "
        "2026-12-21), asked with the skill's tags at the press; no blow "
        "exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(UCataclysmStrikeSkill::StrikeDragsItsTargetFromMetresStat), Held.Tags, 0.0f'):
        "from how far the player's row lets a strike drag its one enemy "
        "(Swallow's skill enchantment, 2026-12-23), asked with the tags of the "
        "skill the gadget is about to cast; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(Stat), SkillTags, 0.0f'):
        "`FromWornRows`, what the player's rows give one skill on one stat (the "
        "Void's skill enchantments, 2026-12-23): figures of the use, stated "
        "under no condition, asked with the skill's own tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(TrapBlastGrowsMetresPerSecondStat), SkillTags, 0.0f'):
        "how fast a waiting trap's circle grows (Impaler's skill enchantment, "
        "WAR-SPR-H-2, 2026-12-21), asked of the trap's player with the tags "
        "of the skill it casts, as it casts; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(GroundForwardLineMetresStat), SkillTags, 0.0f'):
        "how long a strike's burning ground runs forward as a line (Molten "
        "Cleave's skill enchantment, DEM-GAX-H-1, 2026-12-18), asked with the "
        "skill's tags as the ground is laid",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeThrownLodgesSecondsStat), SkillTags, 0.0f'):
        "how long a thrown strike's weapon stays in the wound (Gravepoint's "
        "skill enchantment, DTH-DAG-H-6, 2026-12-12), asked with the skill's "
        "tags at the throw; no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmShapeParamRows.cpp',
     'FName(ProjectileLobbedRadiusMetresStat), SkillTags, 0.0f'):
        "the metres round a lobbed shot's landing it strikes (Bolas's skill "
        "enchantment, WAR-FST-S-4, 2026-12-12), asked with the skill's tags "
        "where its parameters are built, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileRingAtOnceStat), SkillTags, 0.0f'):
        "whether a rack is loosed at once in a ring (Restless Spirits' skill "
        "enchantment, DTH-WND-S-5, 2026-12-12), asked with the skill's tags "
        "where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementMarkAtAimMetresStat), SkillTags, 0.0f'):
        "how far away at the aim a return skill's mark is placed (Echo's "
        "skill enchantment, DEM-DAG-S-4, 2026-12-12), asked with the skill's "
        "tags at the mark; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementForwardThroughEnemiesStat), SkillTags, 0.0f'):
        "whether a move is launched forward through enemies with its blast "
        "at the landing (Recoil Dash's skill enchantment, WAR-2HXB-M-5, "
        "2026-12-12), asked with the skill's tags at the move; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeRearMetresStat), SkillTags, 0.0f'):
        "how far behind a strike it also strikes (Reaping Arc's skill "
        "enchantment, DTH-SPR-H-7, 2026-12-12), asked with the skill's tags "
        "where the swing searches, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeRearDamagePercentStat), SkillTags, 0.0f'):
        "the share of a swing's blow its rear is struck for (Reaping Arc's "
        "skill enchantment, DTH-SPR-H-7, 2026-12-12), asked with the skill's "
        "tags where the swing searches, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(TerrainCrackMetresStat), SkillTags, 0.0f'):
        "how long the crack a blow leaves is (Groundbreaker's skill "
        "enchantment, DEM-HAM-P-3, 2026-12-12), asked with the skill's tags "
        "where the terrain is left, after the blow has landed",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementGoesToAimWithoutTargetStat), SkillTags, 0.0f'):
        "whether a move that needs an enemy may go to the aim without one "
        "(Emberhaul's skill enchantment, DEM-AXE-M-3, 2026-12-12), asked "
        "with the skill's tags before the cast; no blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileBouncesStat), SkillTags, 0.0f'):
        "the bounces a row adds to a projectile skill's own (ruled 2026-10-07), "
        "asked with the skill's tags where it fires, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectilePierceAllStat), SkillTags, 0.0f'):
        "whether a row makes a projectile skill pierce all (ruled 2026-10-07), "
        "asked with the skill's tags where it fires, lands and leaves ground; "
        "a flag, not a modifier of a blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(CannotWalkStat), FGameplayTagContainer(), 0.0f'):
        "whether a worn row forbids the character to walk (ruled 2026-10-08), "
        "asked by CannotWalkByARow for the player controller's refusal of a "
        "step; walking is not a skill, so no tags, and there is no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(HitTakenCancelsSkillsStat), Running->SkillTags, 0.0f'):
        "whether a landed hit cuts short a skill its wearer is using (ruled "
        "2026-10-08), asked by NoteHitTaken once for each running skill with "
        "that skill's tags; a flag about the skill, so the blow that landed "
        "is not handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(BlowDelaySecondsStat), SkillTags, 0.0f'):
        "the seconds a worn row adds to a skill's wind-up (ruled 2026-10-08), "
        "asked by SecondsUntilTheSwingConnects with the skill's tags once it "
        "is paid for; the skill has struck nothing yet, so there is no blow "
        "and no target to hand over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(CanShotgunStat), SkillTags, 0.0f'):
        "the shotgun flag (2026-12-05), asked by CanShotgun with the skill's "
        "tags when a group of a use's instances is made, before any of them "
        "has struck; a flag about the skill, so no blow and no target are "
        "handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDamageCalculation.cpp',
     'FName(UCataclysmDamageCalculation::MinionDefencesPercentOfYoursStat), Minion->TypeTags, 0.0f'):
        "the share of its summoner's armour and resistances a minion takes "
        "(ruled 2026-10-08), asked of the SUMMONER by InheritedDefencesOf with "
        "the minion's own type tags; how large the share is does not depend "
        "on the blow, and the summoner's armour is then asked WITH the blow "
        "through DefenderStat",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(SufferingAuraManaDrainImmunityStat), FGameplayTagContainer(), 0.0f'):
        "whether the dungeon rule Suffering Aura takes no mana from this "
        "character (ruled 2026-10-09), asked by "
        "ImmuneToSufferingAuraManaDrainByARow for the one condition on that "
        "rule's mana loss; the drain is not a skill, so no tags, and there is "
        "no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageTypeImmunityOnHitChanceStat), FGameplayTagContainer(), 0.0f'):
        "the wearer's chance to become immune to the damage type of a hit it "
        "has taken (ruled 2026-10-12), asked by RollDamageTypeImmunityOnHit "
        "after the hit's health is written; the chance belongs to the wearer "
        "and not to a skill, so no tags, and the hit is the attacker's and "
        "already resolved, so no blow is handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageTypeImmunityOnHitSecondsStat), FGameplayTagContainer(), 0.0f'):
        "the seconds that immunity lasts (ruled 2026-10-12), asked in the "
        "same function beside the chance and for the same reason: no tags "
        "and no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRetaliation.cpp',
     'FName(StrikesAsYourOwnHitsStat), FGameplayTagContainer(), 0.0f'):
        "Reciprocity's switch, asked once for a whole retaliation payment "
        'before any blow of it: no skill, so no tags',
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRetaliation.cpp',
     'FName(CannotBeMitigatedStat), FGameplayTagContainer(), 0.0f'):
        "whether what this character's retaliation strikes cannot reduce or "
        "mitigate it (ruled 2026-10-12), asked by CannotBeMitigatedFor where "
        "Pay builds the blow it sends; retaliation is not a skill, so no "
        "tags, and the flag is the retaliating character's own and asks "
        "nothing about the blow it took or the character it strikes, so no "
        "blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(EnemiesImmuneAfterSecondsStat), FGameplayTagContainer(), 0.0f'):
        "how many seconds after its first hit on an enemy that enemy becomes "
        "immune to this character's damage (ruled 2026-10-12), asked of the "
        "attacker by IsImmuneToDamageOf where a blow on the enemy is "
        "resolved; the rule is the attacker's whatever it strikes with, so "
        "no tags, and it is refused for every kind of blow alike, so no blow "
        "and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileCountStat), SkillTags, 0.0f'):
        "the projectiles a row adds to the one a projectile skill fires "
        "(ruled 2026-10-12), asked by ExtraProjectilesWithRows with the "
        "skill's tags where it fires, before any blow exists, as the bounces "
        "a row adds are",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDelayedDamage.cpp',
     'FName(SharePercentStat), FGameplayTagContainer(), 0.0f'):
        "the share of what would reach health that is taken later instead "
        "(ruled 2026-10-12), asked of the struck character by "
        "ShareThatWouldBeDelayed, for DelayShare where a blow's damage "
        "reaches health and, since 2026-10-13, for the two saves from a "
        "lethal blow; the rule is about every blow "
        "its wearer takes, whatever struck it and with whatever, so no tags, "
        "no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDelayedDamage.cpp',
     'FName(SecondsStat), FGameplayTagContainer(), 0.0f'):
        "the seconds a delayed share is drained over (ruled 2026-10-12), "
        "asked beside the share in ShareThatWouldBeDelayed and for the same "
        "character; "
        "no tags, no blow and no target, for the reason the share gives",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(DebuffedEnemiesDealLessPercentStat), FGameplayTagContainer(), 0.0f'):
        "the percent less an enemy deals while it carries a debuff of this "
        "character's (ruled 2026-10-13), asked of the applier by NoteLaid "
        "where a debuff is put on another character; the row is about every "
        "debuff its wearer applies with whatever, so no tags, and a debuff "
        "is not a blow, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(ZoneDebuffsCountUnderStat), FGameplayTagContainer(), 0.0f'):
        "whether a ground zone's owner holds Conduit (ruled 2026-10-13), "
        "asked of the owner by NoteLaid just before the stat above, only "
        "while a zone is laying its effects; a flag of the character's, so "
        "no tags, no blow and no target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(ImmuneAndAppliesNoneStat), FGameplayTagContainer(), 0.0f'):
        "whether a character is given no debuff and lays none (ruled "
        "2026-10-13), asked by HoldsImmuneAndAppliesNone of the target, of "
        "the instigator and of whom the instigator follows where a debuff is "
        "about to be laid, and of a character at its regeneration step; the "
        "row is about every debuff whatever lays it, so no tags, and a "
        "debuff is not a blow, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillEffects.cpp',
     'FName(UCataclysmSkillEffects::DotExplodesAtExpiryChanceStat), Granted, 0.0f'):
        "the chance that a damage over time ailment explodes when it ends by "
        "time (ruled 2026-10-13), asked of the applier where the ended "
        "effect's removal is heard, with the tags that effect granted, so a "
        "row requiring one ailment's tag reaches that ailment alone; no blow "
        "exists yet and the stat is no modifier of one, so no blow and no "
        "target are handed over",
    # THIN AIR, 2026-11-25 (the C5 plan): its flag and the seconds a landed blow breaks it for, asked with no tags as a
    # creature's search weighs a player or the effects line is drawn; no blow is in hand.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(CannotBeTargetedBeyondMetresWhileMovingStat), FGameplayTagContainer(), 0.0f'):
        "Thin Air's metres beyond which a moving player cannot be targeted (the Saboteur rework, 2026-12-02)",
    # BALLISTA'S FAN, WAR-SPR-S-1, 2026-12-10: how many extra bolts a machine's shot fires, and how much less each deals.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(MachineExtraBoltsStat), Asking, 0.0f'):
        "the summoner's count of extra bolts for a machine's shot, asked by ExtraBoltsOfAShot with the machine's "
        "type tags and its placing skill's row tags when it fires; the figure is the machine's, not a blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(MachineExtraBoltLessPercentStat), Asking, 0.0f'):
        "the summoner's per cent less for each extra bolt of a machine's shot, asked by ExtraBoltsOfAShot with "
        "the same tags when it fires; the figure is the machine's, not a blow's",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(UCataclysmProjectileSkill::ProjectileCountStat), Asking, 0.0f'):
        "the summoner's projectile_count, one more whole bolt each for Ballista's and Bolt Turret's shots (issue #3267), "
        "asked by ExtraBoltsOfAShot with the same tags when it fires, and only when they hold Type.Projectile; the count "
        "is the machine's, not a blow's",
    # THE BOLT TURRET'S FAN, WAR-XB-S-1, 2026-12-14: how much less every bolt of a machine's shot deals.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(MachineEveryBoltLessPercentStat), TypeAndPlacingSkillTags(), 0.0f'):
        "the summoner's per cent less for every bolt of a machine's shot, the main bolt among them, asked by "
        "EveryBoltDamageFactor with the machine's type tags and its placing skill's row tags when it fires; the "
        "figure is the machine's, not a blow's",
    # THE EFFIGY'S BOLT, DTH-XB-S-2, 2026-12-18: the percent of the summoner's weapon damage a machine's bolt deals.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(DeployableShootsWeaponPercentStat), TypeAndPlacingSkillTags(), 0.0f'):
        "the percent of the summoner's weapon damage a machine's own bolt deals, asked by ShootsWeaponPercent with "
        "the machine's type tags and its placing skill's row tags at each attack its brain chooses, before the bolt "
        "is fired; the bolt's hit is priced as the summoner's shot when it lands",
    # THE SABOTEUR'S TRAP TIMING, 2026-11-25 (the C1 plan): Hair Trigger's flag, Delayed Fuse's extra second and
    # Volatile Casing's seconds less for each other trap.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(Stat), TrapTags, 0.0f'):
        "the player's own trap-timing figures, asked by SkillTrapTimingFigureOf with the trap's type tags when "
        "a trap is placed or rearmed; no blow and no target exist then",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(Stat), TypeTags, 0.0f'):
        "a stat a summoner's row gives its gadgets (ruled 2026-10-13), asked "
        "of the summoner by SummonersGadgetStat with the gadget's own type "
        "tags, so a row scoped to Type.Deployable matches; each is a flag or "
        "a figure of the gadget's own behaviour, read when the gadget "
        "chooses a target or on its step, with no blow and no target in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(UltimateCostDoublesInsteadOfCooldownStat), FGameplayTagContainer(), 0.0f'):
        "whether a skill in the Ultimate slot has no cooldown and a mana cost "
        "that doubles with each paid use (Mana Weaver's ten-piece bonus, "
        "ruled 2026-10-14), asked by UltimateCostDoublesByARow from "
        "GetBaseCooldown, ManaCostFor and CommitAndBegin; no tags, because "
        "the slot the skill holds decides and not its row's tags, and no "
        "blow or target is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAllyDamageShare.cpp',
     'FName(PercentStat), FGameplayTagContainer(), 0.0f'):
        "the percent of what reaches a nearby ally's health that its wearer "
        "takes (ruled 2026-10-15), asked by PercentHeldBy of the struck "
        "character, of each character beside it and of each wearer when its "
        "share is sent; the rule is about every blow any ally beside the "
        "wearer takes, so no tags, and the blow in hand is the ally's and not "
        "the wearer's, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAreaShareOnAllies.cpp',
     'FName(PercentStat), SkillTags, 0.0f'):
        "the percent of a point-blank skill's blow each ally inside its area "
        "is struck for (ruled 2026-10-15), asked by PercentHeldFor before the "
        "allies are searched for and again when they are struck; the skill's "
        "own tags, because the row requires Type.AOE.PointBlank, and no "
        "target, because the one figure serves every ally of the swing and "
        "the row has no condition",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(SkillSlotIsAGadgetStat), SkillGadgetSlotTags(Slot), 0.0f'):
        "whether a slot is converted into a skill gadget (ruled 2026-10-16), "
        "asked by SlotIsASkillGadget from a slot's press and from the skill "
        "bar with the held skill's tags and the slot's tag, as the lock is "
        "asked; a press is not a blow and the row has no condition, so no "
        "blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVoidAura.cpp',
     'FName(ConsumeChanceStat), FGameplayTagContainer(), 0.0f'):
        "the chance the Null Emperor ten-piece's aura consumes an enemy's shot "
        "(ruled 2026-10-17, O9), asked by ConsumeChanceOf while the wearer "
        "holds ten Void, for a shot in flight and for the line above the "
        "bars; a shot is not one of the wearer's skills, so no tags, and no "
        "blow has landed, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "the three figures of a reprieve from a lethal blow (ruled 2026-10-18, "
        "the Demon King's Regalia's ten-piece), asked by "
        "LethalHitReprieveFigure off the defender when a blow or a tick would "
        "kill; the rule is about any blow, so no tags, and its rows carry no "
        "condition and are scaled only by their own stacks, which the "
        "character's state already counts, so no blow and no target are "
        "handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGroundPound.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "each of Brute's Heart's five Ground Pound stats (ruled 2026-10-17 "
        "and 2026-10-18), asked by StatOf on the regeneration step and at a "
        "kill; the pound is not one of the wearer's skills, so no tags, and "
        "nothing has landed when they are asked, so no blow and no target "
        "are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGroundPound.cpp',
     'FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f'):
        "the wearer's own armour, which the Ground Pound strikes every enemy "
        "near with, asked as the armour nova in "
        "CataclysmAbilitySystemComponent.cpp asks it (Q4 of 2026-10-18); no "
        "skill and no blow of its own is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(TEXT("armor")), FGameplayTagContainer(), Combat ? Combat->GetArmor() : 0.0f'):
        "the summoner's own armour, which each of a Warhound's hits is a "
        "share of (Q5 of 2026-10-18), asked by WarhoundBlow as the armour "
        "nova asks it; the summoner's armour is not a modifier of the "
        "Warhound's blow, so no skill, no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmTauntAura.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "each of Brute's Heart's four taunt aura stats (ruled 2026-10-17 "
        "and 2026-10-18), asked by StatOf on the regeneration step; the aura "
        "is not one of the wearer's skills, so no tags, and the share of "
        "health is judged by the aura itself with the wearer's own state, "
        "so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmReaperSoul.cpp',
     'FName(MinionDeathLeavesSoulStat), FGameplayTagContainer(), 0.0f'):
        "the flag by which a minion's or thrall's death leaves a Soul "
        "(Reaper's Embrace's six-piece, ruled 2026-10-17 and 2026-10-18), "
        "asked by LeaveFor off the commander from the death hook; the bonus "
        "is the commander's and no skill of it is in hand, so no tags, and "
        "nothing has landed on anybody, so no blow and no target are handed "
        "over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(CullPercentPerSoulStrikeStackStat), FGameplayTagContainer(), 0.0f'):
        "the cull per stack of Soul Strike (Reaper's Embrace's ten-piece, "
        "ruled 2026-10-17 and 2026-10-19), asked by CullSharePercentAgainst "
        "off the wearer when its hit lands; the bonus is about every hit of "
        "the wearer's and the ruled row states no tag, so no tags, and the "
        "share is judged on the struck character's health by KillIfLeftBelow "
        "once the hit's damage is written, so no blow and no target are "
        "handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmRisenImps.cpp',
     'FName(ExtraImpsStat), FGameplayTagContainer(), 0.0f'):
        "Open Channel's imps beyond the first, asked of the curser of a "
        "creature that has just died (the demonic tree rework of "
        "2026-11-24); a death is not a skill, so no tags, and no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(LifetimeRenewedEverySecondsStat), FGameplayTagContainer(), 0.0f'):
        "Rekindled's seconds between two lifetimes renewed, asked of the "
        "summoner when a minion's time runs out (the demonic tree rework of "
        "2026-11-24); an expiry is not a skill, so no tags, and no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(KillSpawnsMinionStat), FGameplayTagContainer(), 0.0f'):
        "the flag by which a kill spawns one minion of the first summon skill "
        "held (Reaper's Embrace's ten-piece, ruled 2026-10-19), asked by "
        "SpawnOneAtAKill off the killer at its kill; the bonus is about any "
        "kill and no skill of it is in hand, so no tags, and the kill has "
        "already happened, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmTimeLockRift.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "each of Chronomancer's Time-Lock's seven temporal rift stats "
        "(ruled 2026-10-08, 2026-10-17 and 2026-10-19), asked by StatOf on "
        "the regeneration step; the rift is not one of the wearer's "
        "skills, so no tags, and nothing has landed when they are asked, "
        "so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(AllyBuffsRefusedStat), FGameplayTagContainer(), 0.0f'):
        "whether a character refuses buffs from allies (ruled 2026-10-19), "
        "asked by RefusesBuffsFromAllies of each ally the shared buffs' step "
        "and an aura's two passes are about to give a buff; the row is about "
        "every buff whoever gives it, and the giver's skill is not the "
        "receiver's, so no tags, and a buff is not a blow, so no blow and no "
        "target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDeployableSelfBlast.cpp',
     'FName(FlagStat), FGameplayTagContainer(), 0.0f'):
        "the flag by which a wearer's own deployable's blast strikes the "
        "wearer standing inside it (ruled 2026-10-19, B1-B6), asked by "
        "HeldBy off the wearer at each of the five places a deployable's "
        "blast is struck, before the wearer is looked for; a death blast "
        "has no skill to scope it, so no tags, and the row has no "
        "condition, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(SkillSlotIsATrapStat), SkillGadgetSlotTags(Slot), 0.0f'):
        "whether a slot is converted into a skill trap (ruled 2026-10-19), "
        "asked by SlotIsASkillTrap from a slot's press, from a trap's step "
        "and from the skill bar with the held skill's tags and the slot's "
        "tag, as the gadget's flag is asked; a press is not a blow and the "
        "row has no condition, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(UCataclysmSkillSlots::LockedStat), Template->SkillTags, 0.0f'):
        "the lock of the skill a trap slot's press would use (ruled "
        "2026-10-19, T5 and T19: the press is the skill use), asked by "
        "PressOfASkillTrapSlot with the skill's own tags as "
        "UCataclysmSkillTemplate::CanActivateAbility asks it; a press is "
        "not a blow, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMinion.cpp',
     'FName(Stat), FGameplayTagContainer(TagOfATrap()), 0.0f'):
        "the trap cap bonus and the no-expire flag (traps layer 3, ruled "
        "2026-10-21, M1 and M2), asked by SkillTrapFigureOf off the player "
        "with Type.Trap alone from a placing and from the skill bar; a "
        "placing is not a blow and neither row has a condition, so no blow "
        "and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBasicAttack.cpp',
     'FName(TEXT("attack_speed")), SkillTags, Attribute'):
        "the attack speed both readers pace by, asked by AttackSpeedAfterSlows "
        "(the Ravager tree rework, 2026-11-24): for the basic attack's swing "
        "with no tags, and for a rack's seconds between throws (issue #2233, "
        "ruled 2026-10-23) with the projectile skill's own tags once, when "
        "BeginEmptyingTheRack starts the rack; the attribute the fallback; "
        "nothing has landed, so no blow and no target are handed over",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBasicAttack.cpp',
     'FName(AttackSpeedReductionSuppressedStat), FGameplayTagContainer(), 0.0f'):
        "Relentless's flag that nothing lowers attack speed (the Ravager tree "
        "rework, 2026-11-24), asked by AttackSpeedAfterSlows of the swinger "
        "whatever the skill, and by AttackSpeedIncreasesFor as a Heavy's or a "
        "Special's cooldown is worked out (ruled 2026-12-13); a flag about the "
        "character, so no blow, no target and no tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmDebuffs.cpp',
     'FName(SpreadOnDeathMetresStat), FGameplayTagContainer(), 0.0f'):
        "Deeper Hurt's radius (the Ravager tree rework, 2026-11-24), asked of "
        "whoever applied a Cripple or a Weaken when its carrier dies; the "
        "death is over and no blow or skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(DecayGraceSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Stoked's and Afterglow's seconds before each class's decay (the "
        "Ravager tree rework, 2026-11-24, the owner's tree edit of 2026-12-21 "
        "and the Singularity's tree of the same day), asked in "
        "DecayStartsLaterBySeconds on the regeneration step and at a kill; "
        "time passing is not a blow and no skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HealthRestoredOnFullStat), FGameplayTagContainer(), 0.0f'):
        "Second Wind's share of maximum health (the Ravager tree rework, "
        "2026-11-24), asked when the Fervour pool becomes full; a crossing "
        "of the pool is not a blow and no skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(BossTicksPayAKillEverySecondsStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Ticked'):
        "Patient Blade's seconds between Boss tick payments (the Death trees' "
        "slice C4d2, 2026-11-25), asked in PayForABossTick with the creature "
        "ticked so the row's target_is_boss is judged; a tick is no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(BossHitsCountedAsAKillEveryStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Struck'):
        "Death by Inches' count of hits a kill (the Death trees' slice C4d2, "
        "2026-11-25), asked in CountAHitOnABoss with the creature struck so the "
        "row's target_is_boss is judged; it counts the hit, it does not price it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerCriticalStrikeStat), SkillTags, 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Struck'):
        "the Fervour a landed critical strike pays (the Death trees' slice "
        "C4d1, 2026-11-25), asked in GainOnCriticalStrike with the character "
        "struck so Telling Blows' rarity row is judged, and with the blow's "
        "skill tags since the bundle 3 merge, so Battle Lust's melee row is "
        "scoped; it pays for the critical strike, so no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerKillStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Slain'):
        "the Fervour a kill pays (the Death trees' kill generator, "
        "2026-11-24), asked in GainOnOwnKill with the slain creature so its "
        "rows are tiered by its rarity rung; a kill is not a blow being "
        "priced, so no blow and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(KillDecayGraceSecondsStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Slain'):
        "the seconds a kill holds the decay off (the Death trees' kill "
        "generator, 2026-11-24), asked in NoteOwnKill with the slain "
        "creature, 4 for a Common kill and 8 for an Elite or stronger one; "
        "no blow and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(DecayFloorPercentStat), FGameplayTagContainer(), 0.0f'):
        "Miser's Grip's floor for the kill decay, a share of the full bar "
        "(the Death trees' slice C6c, 2026-11-25), asked in KillDecayStep "
        "since the Singularity's tree (2026-12-21) in MoveDecayStep and "
        "since The Maw's (2026-12-22) in HungerStep, "
        "with the character's own state; no tags: it is the character's.",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWarFervour.cpp',
     'FName(UCataclysmFervour::DecayFloorPercentStat), FGameplayTagContainer(), 0.0f'):
        "the same floor for the War classes' decay out of combat (the bundle "
        "3 merge, obligation 17), asked in OutOfCombatDecayStep with the "
        "character's own state; no tags: it is the character's.",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(OverflowAttackSpeedSecondsStat), FGameplayTagContainer(), 0.0f'):
        "Overflow's window in seconds (the Death trees' slice C6c), asked in "
        "RaisePool when a gain does not fit; no tags: any gain overflows.",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(KillDecayPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "the Fervour lost a second once a kill's hold has run out (the "
        "Death trees' kill generator, 2026-11-24), asked in KillDecayStep "
        "on the regeneration step; time passing is not a blow and no skill "
        "is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyMovedStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "the Fervour a moved enemy pays (the Singularity's tree, 2026-12-21), "
        "asked in GainOnEnemyMoved with the enemy moved so Greater Mass's "
        "rarity row is judged; a move is not a blow being priced, and it "
        "pays whatever moved the enemy, so no blow and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyEatenStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "the Fervour an enemy eaten pays (The Maw's tree, 2026-12-22), asked "
        "in GainOnEnemyEaten with that enemy so its rarity rung picks the "
        "row; it is dead and no blow is being priced, so no blow and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HungerDecayPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "the Fervour hunger takes a second in a dungeon (The Maw's tree, "
        "2026-12-22), asked in HungerStep on the regeneration step; time "
        "passing is not a blow and no skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEating.cpp',
     'FName(ReachMetresStat), FGameplayTagContainer(), 0.0f'):
        "from how far away a Maw eats (2026-12-22), the character's own at "
        "every hit whatever skill made it, so no tags, no blow and no target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEating.cpp',
     'FName(LimitPercentStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "the eating limit (The Maw's tree, 2026-12-22), the character's own "
        "whatever skill struck, with the enemy it is asked about; the hit has "
        "landed and is priced already, so no blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEating.cpp',
     'FName(UCataclysmBelly::EmptyBellyReachStat), FGameplayTagContainer(), 0.0f'):
        "First Bite's reach on an empty belly (The Maw's tree, step 2, "
        "2026-12-22), the character's own, so no tags, no blow and no target",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBelly.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "every figure of the belly but the next (The Maw's tree, step 2, "
        "2026-12-22): how long a meal stays, how far it is spat and what a "
        "meal digested deals. The character's own, asked while time passes "
        "or a skill begins; no blow, no target and no skill's tags",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBelly.cpp',
     'FName(MealsPerEnemyEatenStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "how many meals an enemy eaten becomes (the same step), asked in "
        "TakeIn with that enemy so its rarity rung picks Rich Meat's row; it "
        "is dead and no blow is being priced, so no blow and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(HungerTakesHealthStat), FGameplayTagContainer(), 0.0f'):
        "the share of maximum health Ouroboros makes hunger take a second "
        "(the same step), asked in HungerStep on the regeneration step; no "
        "blow and no skill",
    ('game/Source/Cataclysm/Items/CataclysmMawGear.cpp',
     'FName(EatsGearPercentStat), FGameplayTagContainer(), 0.0f'):
        "the chance that a dropped piece of gear is eaten (The Maw's tree, "
        "step 4, 2026-12-22): a figure of the character's own, asked as a "
        "piece drops, with no blow, target or skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmMawPrey.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "every figure of The Maw's other keystones and choices but Mouth in "
        "the Ground's, which asks with the striking skill's tags (the tree's "
        "step 3, 2026-12-22). The character's own switches and distances: no "
        "row of theirs asks a blow, a target or a skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(MoveDecayPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "the Fervour lost a second once the wait after the last move of an "
        "enemy or hit on a Boss is over (the Singularity's tree, "
        "2026-12-21), asked in MoveDecayStep on the regeneration step; time "
        "passing is not a blow and no skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(MoveDecayGraceSecondsStat), FGameplayTagContainer(), 0.0f'):
        "the seconds of that wait (the Singularity's tree, 2026-12-21), "
        "asked in MoveDecayStep on the regeneration step; time passing is "
        "not a blow and no skill is in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSiphon.cpp',
     'FName(Stat), FGameplayTagContainer(), 0.0f'):
        "every stat of the Soul Collector's Siphon (the Death trees' slice C2, "
        "2026-11-25), asked of its holder on the regeneration step and the "
        "once-a-second pulse; a step is not a blow, so no blow, no target and "
        "no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWadeIn.cpp',
     'FName(MetresStat), FGameplayTagContainer(), 0.0f'):
        "how near an enemy must stand for Wade In to damage it (the Ravager "
        "tree edit, 2026-12-21), asked of its holder on the regeneration step "
        "and for its line on screen; time passing is not a blow, so no blow, "
        "no target and no skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmWadeIn.cpp',
     'FName(WeaponPercentStat), FGameplayTagContainer(), 0.0f'):
        "the share of weapon damage Wade In deals each of them a second (the "
        "Ravager tree edit, 2026-12-21); its row is scaled by the enemies "
        "within 4 metres, which the character's own state counts, so no "
        "blow, no target and no skill",
    # THE RAVAGER'S CAPSTONE OPTIONS OF 2026-12-22.
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(UltimateCooldownStandsStillStat), FGameplayTagContainer(), 0.0f'):
        "Thronged's flag, asked of the character in its step; a cooldown, so no blow, target or skill in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(UltimateCooldownTakenOffPerSecondStat), FGameplayTagContainer(), 0.0f'):
        "Thronged's seconds taken off a second, the same step; its row is scaled by the enemies within 4 metres, which "
        "the character's own state counts",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageHeldWhileEnemiesNearPercentStat), FGameplayTagContainer(), 0.0f'):
        "Long Hold's share, asked of the character a hit takes health from; what is done with the damage, not a "
        "modifier of the blow",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageHeldWithinMetresStat), FGameplayTagContainer(), 0.0f'):
        "Long Hold's radius, the same ask",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageHeldMostHealthPercentStat), FGameplayTagContainer(), 0.0f'):
        "the most Long Hold holds back, the same ask",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageHeldReleasedSecondsStat), FGameplayTagContainer(), 0.0f'):
        "the seconds Long Hold gives the rest back over, the same ask",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmAbilitySystemComponent.cpp',
     'FName(DamageHeldRemovedOnKillHealthPercentStat), FGameplayTagContainer(), 0.0f'):
        "what a kill takes off Long Hold's damage, asked of the killer once the kill is settled; no blow is priced",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmNeverLetsGo.cpp',
     'FName(WithinMetresStat), FGameplayTagContainer(), 0.0f'):
        "Never Lets Go's radius, asked of the walking character each frame; no blow and no skill in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(UGuarded::LethalHitUsesUltimateStat), FGameplayTagContainer(), 0.0f'):
        "Nothing Stops It's flag, read off the defender when a hit would kill, with no skill of its own in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("dot_damage")), TickTags, 100.0f, -1.0f, FCataclysmBlowContext(), -1.0f, Hit.OpponentDistanceMetres, UCataclysmSkillEffects::IsStaggered(Ticked), Ticked'):
        "the applier's dot_damage on each tick its stats priced, with the "
        "character the tick lands on, the distance to it and its stagger "
        "(ruled 2026-10-23, #2235, Q2 (a)); a tick is not a blow, so no blow, "
        "no metres moved before it and no count of enemies struck",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmVitalAttributeSet.cpp',
     'FName(TEXT("dot_damage")), TickTags, 100.0f'):
        "the same dot_damage on the same tick with no target, the denominator "
        "of the ratio (#2235, Q2 (a)): every row that holds without a target "
        "cancels, so what the application baked in is not counted twice",
    # THE DEATH FINISH SLICE A (2026-11-26).
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(SpiritVolleyWeaponPercentStat), FGameplayTagContainer(), 0.0f'):
        "Spirit Volley's percent at a kill: one figure, no row on it asks "
        "about the slain creature or the skill",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(SkillFervourSpendStat), SkillTags, 0.0f'):
        "Soul Fuel's most spent on a use, with the skill's tags; no blow "
        "exists yet when the use is paid for",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(SoulBarrageSpendPercentStat), SkillTags, 0.0f'):
        "Soul Barrage's share of the Fervour held spent on a projectile "
        "skill's use, with the skill's tags; no blow exists yet when the use "
        "is paid for. The Soul Collector tree's slice 7",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(UltimateCooldownResetFervourCostStat), SkillTags, 0.0f'):
        "Reap Again's Fervour spent to reset an Ultimate's cooldown, with the "
        "skill's tags; no blow exists yet when the use is paid for. The Soul "
        "Collector tree's slice 5",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(DamagePerSoulFuelFervourStat), SkillTags, 0.0f'):
        "Soul Fuel's damage for each Fervour, asked when the use is paid for, "
        "with the skill's tags, as a next-use charge is",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(AreaPerFiveFervourSpentStat), SkillTags, 0.0f'):
        "Pyre's area beside the area of effect it widens, with the skill's "
        "tags, as that is asked",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeThrownDropsTheWeaponStat), SkillTags, 0.0f'):
        "whether a thrown strike's weapon is dropped beside the enemy it "
        "struck, to be fetched (Cleaving Blow's skill enchantment, "
        "WAR-AXE-H-7, 2026-12-13), asked with the skill's tags at the throw; "
        "no blow in hand yet",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementSendsAWaveStat), SkillTags, 0.0f'):
        "whether a charge is sent ahead as a wave rather than walked (Cinder "
        "Rush's skill enchantment, DEM-FST-M-4, 2026-12-13), asked with the "
        "skill's tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(FlickerChainReachMetresStat), SkillTags, 0.0f'):
        "how far from the last enemy a flicker chain finds the next (Veilstep's "
        "skill enchantment, DTH-DAG-M-6, 2026-12-13), asked with the skill's "
        "tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(FlickerChainStepsStat), SkillTags, 0.0f'):
        "how many enemies a flicker chain steps to (Veilstep's skill "
        "enchantment, DTH-DAG-M-6, 2026-12-13), asked with the skill's tags at "
        "the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementPloughsStat), SkillTags, 0.0f'):
        "whether a leap ploughs along the ground through enemies instead "
        "(Shockwave Leap's skill enchantment, WAR-HAM-M-4, 2026-12-13), asked "
        "with the skill's tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(MovementThrowsTheWeaponStat), SkillTags, 0.0f'):
        "whether a leap throws the weapon instead of the user (Infernal "
        "Plunge's skill enchantment, DEM-GAX-M-6, 2026-12-13), asked with the "
        "skill's tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSwungAroundMetresStat), SkillTags, 0.0f'):
        "how far around the user a projectile skill is swung instead of fired "
        "(Gallows Chain's skill enchantment, DTH-WHP-S-6, 2026-12-13), asked "
        "with the skill's tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmGameplayAbility.cpp',
     'FName(SkillCooldownSecondsStat), SkillTagsForStats(), 0.0f'):
        "the seconds a row sets one skill's base cooldown to (Gallows Chain's "
        "skill enchantment, DTH-WHP-S-6, 2026-12-13), asked with the tags "
        "every stat of the skill is asked with, where the base cooldown is "
        "read; no blow in hand",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonThrownMetresStat), SkillTags, 0.0f'):
        "how far a summon is thrown to the aimed point instead of rising at "
        "the user (Summon Imp's skill enchantment, DEM-STF-S-6, 2026-12-13), "
        "asked with the skill's tags at the use, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(SummonArrivalDamagePercentStat), SkillTags, 0.0f'):
        "the weapon damage percent a summon's burst deals as it arrives, for a "
        "row stating none of its own (Summon Imp's skill enchantment, "
        "DEM-STF-S-6, 2026-12-13), asked with the skill's tags before the "
        "burst's blow is made; the figure the blow is then made with",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TrapWornRearmSecondsStat), SkillTags, 0.0f'):
        "the seconds a worn trap rearms after each lash, and whether the trap "
        "is worn at all (Snare Line's skill enchantment, WAR-WHP-S-2, "
        "2026-12-13), asked with the skill's tags as the trap is placed, "
        "before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(StrikeCastOnAimedEnemyMetresStat), SkillTags, 0.0f'):
        "how far from the user a strike may be centred on the enemy aimed at "
        "(Reaping Hour's skill enchantment, DTH-DAG-U-1, 2026-12-13), asked "
        "with the skill's tags as the swing is placed, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileOrbitMetresStat), SkillTags, 0.0f'):
        "the radius a use's projectiles circle the user at instead of flying "
        "(Skirmish's skill enchantment, WAR-SW-S-2, 2026-12-13), asked with "
        "the skill's tags as the use is released, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileOrbitSecondsStat), SkillTags, 0.0f'):
        "how long a use's projectiles circle the user (Skirmish's skill "
        "enchantment, WAR-SW-S-2, 2026-12-13), asked with the skill's tags as "
        "the use is released, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileOrbitSecondsPerTurnStat), SkillTags, 0.0f'):
        "the seconds a circling projectile takes for one turn, which is also "
        "how often it may strike one enemy (Skirmish's skill enchantment, "
        "WAR-SW-S-2, 2026-12-13), asked with the skill's tags as the use is "
        "released, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(TerrainWallRingMetresStat), SkillTags, 0.0f'):
        "the radius of a ring of wall raised round the user instead of a wall "
        "along a line, and of the band its strike reaches (Upthrust's skill "
        "enchantment, DEM-HAM-S-2, 2026-12-13), asked with the skill's tags "
        "as the swing's targets are found and as the wall rises, before any "
        "blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(LeapHeldSinkSecondsStat), SkillTags, 0.0f'):
        "the most seconds a held leap sinks its user where it stands instead "
        "of leaping (Barrow Leap's skill enchantment, DTH-GS-M-4, "
        "2026-12-13), asked with the skill's tags as the key is pressed, "
        "before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSkipsStat), SkillTags, 0.0f'):
        "how many times a use's projectiles land along the aim instead of "
        "flying on (Thrown Axe's skill enchantment, WAR-AXE-S-4, "
        "2026-12-13), asked with the skill's tags as the use is released, "
        "before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSkipMetresStat), SkillTags, 0.0f'):
        "the metres between a skipping projectile's landings (Thrown Axe's "
        "skill enchantment, WAR-AXE-S-4, 2026-12-13), asked with the skill's "
        "tags as the use is released, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(ProjectileSkipRadiusMetresStat), SkillTags, 0.0f'):
        "the metres a skipping projectile strikes round each landing "
        "(Thrown Axe's skill enchantment, WAR-AXE-S-4, 2026-12-13), asked "
        "with the skill's tags as the use is released, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplates.cpp',
     'FName(RackHeldManaPerThrowStat), SkillTags, 0.0f'):
        "the mana each axe of a held rack costs, which also makes the rack "
        "held (Butcher's Bill's skill enchantment, DEM-AXE-U-5, 2026-12-13), "
        "asked with the skill's tags for the use's cost, its cooldown and "
        "each throw, before any blow exists",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmSkillTemplate.cpp',
     'FName(SnareBankedWispsMostStat), SkillTags, 0.0f'):
        "the most wisps a snare holds instead of letting them loose (Soul "
        "Snare's skill enchantment, DTH-WND-P-7, 2026-12-13), asked with the "
        "skill's tags as the curse is laid, before any blow exists",
    ('game/Source/Cataclysm/Interface/CataclysmSkillBar.cpp',
     'FName(UCataclysmSkillTemplate::SnareBankedWispsMostStat), Ability->SkillTagsForStats(), 0.0f'):
        "whether a slot's skill banks wisps, and how many, for the count the "
        "skill bar shows beside its icon (Soul Snare's skill enchantment, "
        "DTH-WND-P-7, 2026-12-13), asked with the skill's tags as the bar is "
        "drawn, with no blow at all",
}

#: EMPTY FROM ISSUE #1992 TO THE DEATH TREES' KILL GENERATOR (2026-11-24). The
#: two critical strike lookups were its first entries, and both hand over the
#: distance and the stagger since #1992. The two below hand over the slain
#: creature only, and a row asking either condition on their stats is refused
#: by the generator, which `CONDITIONS_OF_A_HIT_DEALT_AN_ASKER_DOES_NOT_PASS`
#: in `tools/generate_datatables.py` says, so no such row can ship and grant
#: nothing.
TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER: dict[tuple[str, str], str] = {
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(BossTicksPayAKillEverySecondsStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Ticked'):
        "asked at a tick: the creature is handed over for whether it is a "
        "Boss, and the generator refuses a row on this stat asking the distance "
        "or the stagger (slice C4d2)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(BossHitsCountedAsAKillEveryStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Struck'):
        "asked after a landed hit to count it: the creature is handed over for "
        "whether it is a Boss, and the generator refuses a row on this stat "
        "asking the distance or the stagger (slice C4d2)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerCriticalStrikeStat), SkillTags, 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Struck'):
        "asked after a landed critical strike: the character struck is handed "
        "over for its rarity rung, and the generator refuses a row on this "
        "stat asking the distance or the stagger (slice C4d1)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerKillStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Slain'):
        "asked at a kill: the slain creature is handed over for its rarity "
        "rung, and how far away or how staggered a dead creature is has no "
        "row that asks it",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(KillDecayGraceSecondsStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Slain'):
        "asked at a kill, for the same reason as the Fervour the kill pays",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyMovedStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "asked after an enemy was moved: it is handed over for its rarity rung "
        "(Greater Mass), and the generator refuses a row on this stat asking the "
        "distance or the stagger (the Singularity's tree, 2026-12-21)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmFervour.cpp',
     'FName(PerEnemyEatenStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "asked after an enemy was eaten, for its rarity rung; it is dead, and "
        "the generator refuses a row on this stat asking the distance or the "
        "stagger (The Maw's tree, 2026-12-22)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmBelly.cpp',
     'FName(MealsPerEnemyEatenStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "asked after an enemy was eaten, for its rarity rung, as the Fervour "
        "it pays is (The Maw's tree, step 2, 2026-12-22)",
    ('game/Source/Cataclysm/AbilitySystem/CataclysmEating.cpp',
     'FName(LimitPercentStat), FGameplayTagContainer(), 0.0f, -1.0f, FCataclysmBlowContext(), -1.0f, -1.0f, false, Enemy'):
        "the eating limit has no row under a condition, and the generator "
        "refuses one on it: it is not in CONDITIONED_STATS_WITH_AN_ASKER "
        "(The Maw's tree, 2026-12-22)",
}


def test_the_reader_finds_the_call_sites_it_is_meant_to() -> None:
    """The control. A broken reader makes every check below vacuous."""
    found = call_sites()
    assert found, "no call site was found at all; the reader is broken"
    files = {file for file, _ in found}
    assert A_CALL_SITE_THAT_HANDS_OVER_EVERYTHING in files, (
        f"{A_CALL_SITE_THAT_HANDS_OVER_EVERYTHING} holds the one call that "
        "hands over the whole blow and was not found, so the reader is broken")
    assert any(len(args) >= 9 for args in found.values()), (
        "no call was read as passing nine arguments, so the argument split is "
        "broken and every check below would pass on nothing")


def test_the_stripping_of_comments_actually_happens() -> None:
    """Without this, a name in a comment would count as a call."""
    path = REPO_ROOT / A_CALL_SITE_THAT_HANDS_OVER_EVERYTHING
    raw = path.read_text(encoding="utf-8", errors="replace")
    assert A_COMMENT_IN_THAT_FILE in raw, (
        "the comment this check is anchored to has been reworded; re-anchor it "
        "rather than deleting this test, which is the only thing keeping the "
        "reader honest")
    assert A_COMMENT_IN_THAT_FILE not in code_only(raw), (
        "code_only left a comment in place, so a name in prose would be read "
        "as a call")


def test_every_call_site_is_in_the_inventory() -> None:
    found = call_sites()
    new = sorted(set(found) - set(INVENTORY))
    assert not new, (
        "these calls to StatForSkill are not in INVENTORY in this file:\n"
        + "\n".join(f"  {file}\n    {args}" for file, args in new)
        + "\n\nEither a call site was added, or an existing one's arguments "
        "changed -- the key is the whole argument list, so a changed argument "
        "reads as a new entry and a gone one. Add it with ONE SHORT REASON for "
        "what it hands over, the way every entry there carries one. Issue #1992."
        f"\n\nScope: parsed by matching parentheses over comment-stripped and "
        f"string-stripped source, under {SOURCE_ROOT.name}, tests excluded. "
        f"{len(found)} call sites were found in this tree.")


def test_the_inventory_holds_no_call_site_that_has_gone() -> None:
    """A list that keeps dead entries rots into an allowance that excuses everything."""
    found = call_sites()
    gone = sorted(set(INVENTORY) - set(found))
    assert not gone, (
        "INVENTORY lists these calls and the source no longer holds them:\n"
        + "\n".join(f"  {file}\n    {args}" for file, args in gone)
        + "\n\nA call site was removed or its arguments changed. Take the "
        "entry out, or update it to what the call now hands over.")


def test_a_call_that_hands_over_a_target_hands_over_the_distance_and_the_stagger() -> None:
    """Issue #1992's own finding, asserted rather than only inventoried."""
    short = []
    for key, args in call_sites().items():
        if len(args) <= TARGET or args[TARGET] == DEFAULTS[TARGET]:
            continue          # hands over no target, so this says nothing
        if args[DISTANCE] == DEFAULTS[DISTANCE] or args[STAGGER] == DEFAULTS[STAGGER]:
            if key not in TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER:
                short.append(key)
    assert not short, (
        "these calls hand over a target and leave the distance or the stagger "
        "at its default:\n"
        + "\n".join(f"  {file}\n    {args}" for file, args in short)
        + "\n\nA row on that stat asking target_within_metres or "
        "target_is_staggered would be accepted by every check, ship, and grant "
        "nothing. Pass them, or list the call in "
        "TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER with the reason. "
        "Issue #1992.")


def test_the_exemption_list_holds_nothing_that_now_hands_them_over() -> None:
    """A name that gained its arguments must leave the list, or the list rots."""
    found = call_sites()
    fixed = []
    for key in TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER:
        args = found.get(key)
        if args is None:
            continue          # the other test reports a vanished call site
        if (args[DISTANCE] != DEFAULTS[DISTANCE]
                and args[STAGGER] != DEFAULTS[STAGGER]):
            fixed.append(key)
    assert not fixed, (
        f"{sorted(fixed)} are listed as deliberately not handing over the "
        "distance and the stagger, and now hand over both. Take them out of "
        "TARGET_WITHOUT_THE_DISTANCE_OR_THE_STAGGER.")
