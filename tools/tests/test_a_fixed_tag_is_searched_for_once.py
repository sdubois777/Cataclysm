"""A function that answers with fixed gameplay tags searches the tag list for each of them once, not at each call.

WHY. Issue #3032, the frame rate. In a recording of 2026-12-21 the game searched the tag list for a name about 14,000
times in each frame. Nearly all of those searches came from small functions such as `UCataclysmSkillEffects::StunnedTag`,
which answer with one fixed tag and searched for it at every call, and from the words in the line over a creature. They
keep their tag in an `FCataclysmNamedTag` now. A new function written the old way costs a search at each call again, and
no other test would notice it, so this file reads the source for it.

WHAT IT READS: every .cpp and .h file of the game's main module except its tests and `FCataclysmNamedTag` itself, with
the comments taken out.
WHAT IT DOES NOT SEE: a search inside any other function, one that takes an argument or does something else besides.
Those are left as they are, because they run when a skill is used, when a hit lands, on a death, or while loading.
"""

from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

from check_hidden_members import matching, without_comments  # noqa: E402

MODULE = REPO_ROOT / "game" / "Source" / "Cataclysm"

#: `FCataclysmNamedTag` itself, which does the one search the others are spared.
THE_NAMED_TAG = ("AbilitySystem/CataclysmNamedTag.h", "AbilitySystem/CataclysmNamedTag.cpp")

#: Asks the engine to search its tag list for a name.
SEARCH = re.compile(r"\bRequestGameplayTag\s*\(")

#: The head of a function that answers with a tag or a list of tags, up to its opening brace.
TAG_FUNCTION = re.compile(
    r"^[ \t]*(?:static\s+)?FGameplayTag(?:Container)?\s+((?:\w+::)*\w+)\s*\(([^;{}]*)\)\s*(?:const\s*)?\{", re.M)

#: The files under Interface/, which is drawn again in every frame, that may search directly, and how often in the text.
INTERFACE_SEARCHES = {
    "Interface/CataclysmPlayerEffects.cpp": 1,  # the effects on the player alone
}

REMEDY = ('\nKeep the tag, with #include "AbilitySystem/CataclysmNamedTag.h":\n'
          '    static const FCataclysmNamedTag Named(TEXT("The.Tag"));\n'
          '    return Named.Get();')


def sources() -> dict[str, str]:
    """The text of every file this test reads, without comments, by its path in the module."""
    return {path.relative_to(MODULE).as_posix(): without_comments(path.read_text(encoding="utf-8"))
            for path in sorted([*MODULE.rglob("*.cpp"), *MODULE.rglob("*.h")])
            if "Tests" not in path.relative_to(MODULE).parts
            and path.relative_to(MODULE).as_posix() not in THE_NAMED_TAG}


def tag_functions(code: str) -> list[tuple[str, str, str]]:
    """The name, the arguments and the body of each function in `code` that answers with a tag or a list of tags."""
    return [(head[1], head[2].strip(), code[head.end() - 1:matching(code, head.end() - 1)])
            for head in TAG_FUNCTION.finditer(code)]


def fills_a_static(body: str, at: int) -> bool:
    """Whether the statement holding the search at `at` fills a `static const FGameplayTag`, which happens only once."""
    return re.split(r"[;{}]", body[:at])[-1].strip().startswith("static const FGameplayTag ")


def searching_at_each_call(code: str) -> list[str]:
    """The functions in `code` that take no argument, answer with tags, and search for one at each call: themselves, or
    through a function of the same file that is given the name."""
    functions = tag_functions(code)
    helpers = [name for name, arguments, body in functions if arguments and SEARCH.search(body)]
    found = []
    for name, arguments, body in functions:
        itself = any(not fills_a_static(body, search.start()) for search in SEARCH.finditer(body))
        if not arguments and (itself or any(re.search(rf"\b{re.escape(helper)}\s*\(", body) for helper in helpers)):
            found.append(name)
    return found


def made_at_each_call(code: str) -> list[str]:
    """Each `FCataclysmNamedTag` in `code` that is not a static: it is made again, and so searches again, at each call."""
    return [found[0] for found in re.finditer(r"\bFCataclysmNamedTag\b\s*\w*\s*[({]", code)
            if not code[:found.start()].endswith("static const ")]


def test_no_function_that_answers_with_fixed_tags_searches_at_each_call():
    files = sources()
    read = {name for code in files.values() for name, arguments, _ in tag_functions(code) if not arguments}
    # THE CONTROL: the scan reads functions of each of the four shapes there are.
    for known in ("UCataclysmSkillEffects::StunnedTag", "UCataclysmSkillTemplate::ElementTag", "TagOfATrap",
                  "UCataclysmDebuffs::DebuffRoots"):
        assert known in read, f"the scan found {len(read)} functions in {len(files)} files, and not {known}"
    offenders = [f"{path}: {name}" for path, code in files.items() for name in searching_at_each_call(code)]
    assert not offenders, "\n".join(offenders) + REMEDY


def test_the_interface_searches_the_tag_list_directly_in_one_place_only():
    found = {path: len(SEARCH.findall(code)) for path, code in sources().items()
             if path.startswith("Interface/") and SEARCH.search(code)}
    assert found == INTERFACE_SEARCHES, f"direct searches under Interface/ are {found}" + REMEDY


def test_every_named_tag_is_kept_in_a_static():
    files = sources()
    assert sum(code.count("static const FCataclysmNamedTag ") for code in files.values()) > 0, "the scan found none"
    offenders = [f"{path}: {text}" for path, code in files.items() for text in made_at_each_call(code)]
    assert not offenders, "\n".join(offenders) + REMEDY


@pytest.mark.parametrize("body, said", [
    ('return UGameplayTagsManager::Get().RequestGameplayTag(\n\t\tFName(TEXT("A.B")), false);', True),
    ('static FGameplayTag Kept;\n\tKept = FGameplayTag::RequestGameplayTag(FName(TEXT("A.B")), false);\n\treturn Kept;', True),
    ('return Searched(TEXT("A.B"));', True),
    ('static const FGameplayTag Kept =\n\t\tFGameplayTag::RequestGameplayTag(FName(TEXT("A.B")), false);\n\treturn Kept;', False),
    ('static const FCataclysmNamedTag Named(TEXT("A.B"));\n\treturn Named.Get();', False),
    ('// not RequestGameplayTag(FName(TEXT("A.B")))\n\treturn FGameplayTag();', False),
])
def test_the_rule_sees_a_search_however_it_is_written(body, said):
    helper = ("FGameplayTag Searched(const TCHAR* Name)\n{\n"
              "\treturn FGameplayTag::RequestGameplayTag(FName(Name), false);\n}\n\n")
    code = without_comments(helper + f"FGameplayTag UCataclysmMadeUp::OneTag()\n{{\n\t{body}\n}}\n")
    assert searching_at_each_call(code) == (["UCataclysmMadeUp::OneTag"] if said else [])


def test_the_rule_sees_a_named_tag_that_is_no_static():
    assert made_at_each_call('static const FCataclysmNamedTag Named(TEXT("A.B"));') == []
    assert made_at_each_call('const FCataclysmNamedTag Named(TEXT("A.B"));') == ["FCataclysmNamedTag Named("]
    assert made_at_each_call('return Word(FCataclysmNamedTag(TEXT("A.B")));') == ["FCataclysmNamedTag("]
