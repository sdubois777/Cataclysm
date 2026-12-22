"""Under Conduit, every on-hit and on-kill effect fires for a follower's blow, so no raiser of those events leaves one out.

WHY THIS EXISTS. The project owner ruled on 2026-12-20: "any on kill effects you have should be triggered by
conduit", and "what the player expects is what we should be building". Until that day the character's hit listener,
`ACataclysmPlayerCharacter::OnSomethingWasHit`, left a minion's blow out of seven effects one by one, each with its
own `!Cast<ACataclysmMinion>(Notice.DealtBy)`: Patient Blade, Reaper's Embrace's cull, Thousand Deaths' chain,
Crossfire, the Berserker's Frenzy Fervour, the critical strike Fervour and Death by Inches. Each was written in good
faith; together they made Conduit mean less than its text. A thrall was never left out by any of them, because a
cast to `ACataclysmMinion` misses it, so the same blow counted for one kind of follower and not the other.

WHAT THIS CHECKS. Every function in the game module that raises `hit_dealt`, `first_hit_dealt`,
`first_hit_of_an_attack`, `critical_strike` or `kill` through `ActOnEvent(` holds no cast to `ACataclysmMinion` of
who dealt the blow or the kill (`DealtBy`, `Attacker`, `Killer`, `KillingCauser`) and no `IsA` test of one, comments
left out. A cast of the struck target is not an exclusion and is not counted: the hit log's line for a blow landing
on your minion makes one. The two things in the hit listener that must still tell a follower's blow apart
are not effects -- the floor's combat summary, which the minion already counted, and the drawbacks' "hit of the
wearer", ruled R3 on 2026-12-18 -- and they ask `UCataclysmCombatEvents::IsACountedFollowersBlow`. So does Follow
Through, which has no attack of yours to repeat for a minion's kill, and the kill listener, which reads a
follower's kill tags. The set of functions calling that helper is compared whole, so a new caller is a decision
somebody reads rather than a quiet exception.

WHAT IT DOES NOT CHECK. That an exclusion written some other way -- through a helper function that casts -- is
absent; that the events reach rows at all; or anything in play. The Unreal tests named in the pull request that added
this file do that. Ruled by the coordinating session on 2026-12-20.
"""
from __future__ import annotations

import pathlib
import re

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
SOURCE = REPO_ROOT / "game" / "Source" / "Cataclysm"

EVENTS = ("hit_dealt", "first_hit_dealt", "first_hit_of_an_attack", "critical_strike", "kill")
RAISES = re.compile(r'ActOnEvent\(\s*FName\(\s*TEXT\(\s*"(' + "|".join(EVENTS) + r')"\s*\)\s*\)')
# A CAST OF WHO DEALT THE BLOW, not of who was struck: the hit log's line for a blow landing on your minion casts the
# target, and that is not an exclusion of a minion's blow.
DEALERS = r"(?:DealtBy|Attacker|Killer|KillingCauser)"
EXCLUDES = re.compile(
    r"Cast<\s*(?:const\s+)?ACataclysmMinion\s*>\s*\([^()]*?\b" + DEALERS + r"\b[^()]*\)"
    r"|\b" + DEALERS + r"\s*(?:->|\.)\s*IsA\s*[<(]"
    r"|\bIsA\s*<[^>]*>\s*\([^()]*?\b" + DEALERS + r"\b"
)
DEFINITION = re.compile(r"^[A-Za-z][\w:<>,\s\*&]*?\b(\w+::~?\w+)\s*\(", re.MULTILINE)
HELPER = "IsACountedFollowersBlow"

# The raisers known when this was written. Each must still be found, so the scan cannot pass by finding nothing.
KNOWN_RAISERS = {
    "ACataclysmPlayerCharacter::OnSomethingWasHit",
    "ACataclysmPlayerCharacter::OnSomethingDied",
    "UCataclysmFervour::CreditAFollowersKill",
    "UCataclysmFervour::CreditAKillWithoutADeath",
}

# Who may tell a follower's blow apart, and why. Compared as a set.
HELPER_CALLERS = {
    # The combat summary (the minion counted the blow already) and the drawbacks' hit of the wearer (R3); and the
    # tags its rows are matched by. One call, read three ways.
    "ACataclysmPlayerCharacter::OnSomethingWasHit",
    # The tags a follower's kill is matched by.
    "ACataclysmPlayerCharacter::OnSomethingDied",
    # Follow Through repeats an attack of yours, and a follower's kill has none.
    "UCataclysmFollowThrough::IsOwnMeleeKill",
    # Whether a follower made a kill, for "an enemy dies ... to one of your minions" (the Necromancer's starting node,
    # 2026-12-21). It pays for such a kill and leaves nothing out: under Conduit the kill is still the minion's.
    "UCataclysmCombatEvents::IsAKillByAFollowerOf",
}


def without_comments(code: str) -> str:
    """The code with every comment blanked, strings and character literals kept, line breaks kept."""
    out: list[str] = []
    i, n = 0, len(code)
    while i < n:
        c = code[i]
        if code.startswith("//", i):
            j = code.find("\n", i)
            i = n if j < 0 else j
        elif code.startswith("/*", i):
            j = code.find("*/", i + 2)
            end = n if j < 0 else j + 2
            out.append("\n" * code.count("\n", i, end))
            i = end
        elif c in "\"'":
            j = i + 1
            while j < n and code[j] != c:
                j += 2 if code[j] == "\\" else 1
            out.append(code[i : j + 1])
            i = j + 1
        else:
            out.append(c)
            i += 1
    return "".join(out)


def function_bodies(code: str) -> dict[str, str]:
    """Each out-of-line member function definition's name and its body, braces matched."""
    bodies: dict[str, str] = {}
    for match in DEFINITION.finditer(code):
        name = match.group(1)
        # The opening brace after the parameter list, before any semicolon: a declaration has none.
        depth, j = 0, match.end() - 1
        while j < len(code):
            if code[j] == "(":
                depth += 1
            elif code[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        k = j + 1
        while k < len(code) and code[k] not in "{;":
            k += 1
        if k >= len(code) or code[k] != "{":
            continue
        depth, end = 0, k
        while end < len(code):
            if code[end] == "{":
                depth += 1
            elif code[end] == "}":
                depth -= 1
                if depth == 0:
                    break
            end += 1
        bodies[name] = bodies.get(name, "") + code[k : end + 1]
    return bodies


def scan() -> tuple[dict[str, str], set[str]]:
    raisers: dict[str, str] = {}
    callers: set[str] = set()
    for path in sorted(SOURCE.rglob("*.cpp")):
        if "Tests" in path.relative_to(SOURCE).parts:
            continue
        code = without_comments(path.read_text(encoding="utf-8"))
        for name, body in function_bodies(code).items():
            if RAISES.search(body):
                raisers[name] = body
            if re.search(r"\b" + HELPER + r"\s*\(", body) and not name.endswith("::" + HELPER):
                callers.add(name)
    return raisers, callers


def test_no_raiser_of_a_hit_or_kill_event_leaves_a_follower_out() -> None:
    raisers, _ = scan()
    print(f"scope: {len(raisers)} functions raise {', '.join(EVENTS)}: {', '.join(sorted(raisers))}")
    missing = KNOWN_RAISERS - set(raisers)
    assert not missing, f"the scan no longer finds these raisers, so it may be finding nothing: {sorted(missing)}"
    offenders = {
        name: [m.group(0)[:80] for m in EXCLUDES.finditer(body)]
        for name, body in raisers.items()
        if EXCLUDES.search(body)
    }
    assert not offenders, (
        "a function raising a hit or kill event casts to ACataclysmMinion or asks IsA, which is how a follower's "
        "blow was left out of an effect before the owner's ruling of 2026-12-20. Ask "
        f"UCataclysmCombatEvents::{HELPER} if this is not an effect: {sorted(offenders)}"
    )


def test_only_the_named_functions_tell_a_followers_blow_apart() -> None:
    _, callers = scan()
    print(f"scope: {HELPER} is called from {sorted(callers)}")
    assert callers == HELPER_CALLERS, (
        f"{HELPER} is called from {sorted(callers)}; expected {sorted(HELPER_CALLERS)}. A new caller is a new thing "
        "a follower's blow under Conduit does not do: add it here with its reason, or do not add it."
    )


def test_the_comment_stripper_keeps_a_cast_in_code_and_drops_one_in_a_comment() -> None:
    code = (
        'void A::F()\n{\n\t// Cast<ACataclysmMinion>(x)\n\t/* IsA(y) */\n\tconst char* s = "//";\n'
        "\tif (!Cast<ACataclysmMinion>(z)) {}\n}\n"
    )
    stripped = without_comments(code)
    assert stripped.count("Cast<ACataclysmMinion>") == 1
    assert "IsA(" not in stripped
    assert '"//"' in stripped
    assert function_bodies(stripped)["A::F"].count("Cast<ACataclysmMinion>") == 1


def test_the_pattern_finds_a_dealers_cast_and_passes_a_targets() -> None:
    assert EXCLUDES.search("if (!Cast<ACataclysmMinion>(Notice.DealtBy))")
    assert EXCLUDES.search("Cast<const ACataclysmMinion>(Notice.KillingCauser) != nullptr")
    assert EXCLUDES.search("Notice.Killer->IsA(ACataclysmMinion::StaticClass())")
    assert not EXCLUDES.search("&& Cast<ACataclysmMinion>(Notice.Target)\n\t\t&& IsOwnedBy(Notice.Attacker, this)")
