"""`tools/check_includes.py`: a .cpp that uses a project type its own includes do not reach.

The cases run on a small source tree written for each test, in the layout of `game/Source` (a module folder, then a
folder, then the header), so each test states exactly what is in view. The last test runs the check over the real tree.
"""
from __future__ import annotations

import pathlib
import re
import sys

import pytest

REPO_ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import check_includes  # noqa: E402

DEFINED = """#pragma once
struct MOD_API FDefined
{
\tint Value = 0;
};

class MOD_API UThing : public UObject
{
};
"""
FORWARD = """#pragma once
struct FDefined;
class UThing;
"""
CHAIN = """#pragma once
#include "Kinds/Defined.h"
"""
SKIP = """#pragma once
namespace Skip
{
	void Report();
}
"""
SKIP_CHAIN = """#pragma once
#include "Kinds/Skip.h"
"""
# A PROJECT HEADER THAT REOPENS AN ENGINE NAMESPACE, which the check must never treat as the project's.
ENGINE = """#pragma once
namespace UE
{
	void Helper();
}
"""


def _tree(tmp_path: pathlib.Path, cpp_text: str) -> tuple[pathlib.Path, pathlib.Path]:
    """A source root holding the three headers and one .cpp with `cpp_text`; returns (root, .cpp)."""
    source = tmp_path / "Source"
    kinds = source / "Mod" / "Kinds"
    kinds.mkdir(parents=True)
    (kinds / "Defined.h").write_text(DEFINED, encoding="utf-8")
    (kinds / "Forward.h").write_text(FORWARD, encoding="utf-8")
    (kinds / "Chain.h").write_text(CHAIN, encoding="utf-8")
    (kinds / "Skip.h").write_text(SKIP, encoding="utf-8")
    (kinds / "SkipChain.h").write_text(SKIP_CHAIN, encoding="utf-8")
    (kinds / "Engine.h").write_text(ENGINE, encoding="utf-8")
    cpp = source / "Mod" / "Uses" / "Uses.cpp"
    cpp.parent.mkdir(parents=True)
    cpp.write_text(cpp_text, encoding="utf-8")
    return source, cpp


def _report(tmp_path: pathlib.Path, cpp_text: str) -> check_includes.FileReport:
    source, cpp = _tree(tmp_path, cpp_text)
    return check_includes.Index(source).check(cpp)


def test_a_type_used_by_value_with_only_a_forward_declaration_in_view_fails(tmp_path):
    """The forge window's build 2 of 2026-11-25: a struct used by value, its header never included."""
    report = _report(tmp_path, '#include "Kinds/Forward.h"\n\nvoid Use()\n{\n\tFDefined Held;\n}\n')
    assert [(use.name, use.line) for use in report.failing()] == [("FDefined", 5)]


def test_a_cast_to_a_class_with_only_a_forward_declaration_in_view_fails(tmp_path):
    """`CataclysmEnemyCommanderTests.cpp` of 2026-09-13: `Cast<T>` needs the class."""
    report = _report(tmp_path, '#include "Kinds/Forward.h"\n\nvoid Use(UObject* Any)\n{\n'
                               '\tUThing* Thing = Cast<UThing>(Any);\n}\n')
    assert [(use.name, use.line) for use in report.failing()] == [("UThing", 5)]
    assert [(use.name, use.line) for use in report.notes()] == [("UThing", 5)]


FIND_ROW = ('\n\nvoid Use(UDataTable* Table)\n{\n'
            '\tconst FDefined* Row = Table->FindRow<FDefined>(FName("Row"), TEXT("Use"), false);\n}\n')


def test_find_row_with_only_a_forward_declaration_in_view_fails(tmp_path):
    """Issue #2922, window ar-w1 of 2026-11-25: `FindRow<FCataclysmAffixRow>` calls `T::StaticStruct()`, needs the
    whole struct, and cost a build while this check reported nothing."""
    report = _report(tmp_path, '#include "Kinds/Forward.h"' + FIND_ROW)
    assert [(use.name, use.line) for use in report.failing()] == [("FDefined", 5)]


def test_find_row_with_the_defining_header_included_is_not_a_use(tmp_path):
    """The control for the test above: the same file, the defining header included instead."""
    report = _report(tmp_path, '#include "Kinds/Defined.h"' + FIND_ROW)
    assert report.uses == []


@pytest.mark.parametrize("template", ["FindRow", "GetAllRows", "ForeachRow", "GetDefault", "GetMutableDefault",
                                      "LoadObject", "FindObject", "MakeShared", "MakeUnique"])
def test_every_engine_template_that_needs_the_whole_type_fails_with_a_forward_declaration(tmp_path, template):
    report = _report(tmp_path, f'#include "Kinds/Forward.h"\n\nvoid Use()\n{{\n\tauto Got = {template}<FDefined>();\n}}\n')
    assert [(use.name, use.line) for use in report.failing()] == [("FDefined", 5)]


def test_a_pointer_or_reference_with_only_a_forward_declaration_is_a_note(tmp_path):
    source, cpp = _tree(tmp_path, '#include "Kinds/Forward.h"\n\nvoid Use(const FDefined& Held, UThing* Thing)\n{\n}\n')
    report = check_includes.Index(source).check(cpp)
    assert report.failing() == []
    assert {use.name for use in report.notes()} == {"FDefined", "UThing"}
    assert check_includes.main([str(cpp)], source=source) == 0


def test_a_type_reached_through_another_header_is_in_view(tmp_path):
    report = _report(tmp_path, '#include "Kinds/Chain.h"\n\nvoid Use()\n{\n\tFDefined Held;\n'
                               '\tUThing* Thing = NewObject<UThing>();\n}\n')
    assert report.uses == []


def test_a_type_named_only_in_a_comment_or_a_string_is_not_a_use(tmp_path):
    report = _report(tmp_path, '// FDefined is not used here.\n/* Nor is UThing. */\n'
                               'const TCHAR* Name = TEXT("FDefined");\nconst char* Other = "UThing";\n')
    assert report.uses == []


def test_a_block_comment_keeps_the_line_numbers_of_what_follows(tmp_path):
    report = _report(tmp_path, '#include "Kinds/Forward.h"\n/*\n * Three\n * lines\n */\nvoid Use()\n{\n'
                               '\tFDefined Held;\n}\n')
    assert [(use.name, use.line) for use in report.failing()] == [("FDefined", 8)]


def test_the_exit_code_says_what_was_found_and_a_check_over_nothing_is_not_a_pass(tmp_path, capsys):
    source, cpp = _tree(tmp_path, '#include "Kinds/Forward.h"\n\nvoid Use()\n{\n\tFDefined Held;\n}\n')
    assert check_includes.main([str(cpp)], source=source) == 1
    printed = capsys.readouterr().out
    assert "FAILS: FDefined on line(s) 5" in printed
    assert check_includes.LIMITS in printed
    assert check_includes.main([str(tmp_path / "nothing.cpp")], source=source) == 2


def test_no_cpp_under_game_source_uses_a_type_it_cannot_see(capsys):
    """The whole tree, in the default run: 1.7 to 1.9 s for 589 files when measured on 2026-11-25 on the project's
    machine, under the 5 s the coordinating session allowed for it (the suite's length is issue #2602). The namespace
    check added 0.6 to 1.0 s: 2.41 to 2.50 s before and 2.97 to 3.53 s after, over 792 files, three runs each, measured
    2026-12-11 on the project's machine with other sessions working on it."""
    result = check_includes.main(["--all"])
    printed = capsys.readouterr().out
    assert result == 0, printed
    assert " 0 type(s) used that the file cannot see" in printed
    assert " 0 namespace(s) used that the file cannot see" in printed


# ---------------------------------------------------------------------------------------------------------------------
# NAMESPACES (2026-12-11). `CataclysmBossFloorTests.cpp` called `CataclysmTestSkip::ReportSkippedHalf` without including
# `Tests/CataclysmTestSkip.h`; the unity build hid it until a branch edited the file, and the build failed. The type
# check could not see it, because a namespace function is no type.
# ---------------------------------------------------------------------------------------------------------------------


def _namespace_uses(report: check_includes.FileReport) -> list[tuple[str, int]]:
    return [(use.name, use.line) for use in report.uses if use.namespace]


def test_a_namespace_function_without_its_header_fails(tmp_path):
    report = _report(tmp_path, '#include "Kinds/Defined.h"\n\nvoid Use()\n{\n\tSkip::Report();\n}\n')
    assert _namespace_uses(report) == [("Skip", 5)]
    assert all(use.fails for use in report.uses if use.namespace)


def test_a_namespace_reached_through_its_header_or_a_chain_is_in_view(tmp_path):
    direct = _report(tmp_path / "direct", '#include "Kinds/Skip.h"\n\nvoid Use()\n{\n\tSkip::Report();\n}\n')
    chained = _report(tmp_path / "chained", '#include "Kinds/SkipChain.h"\n\nvoid Use()\n{\n\tSkip::Report();\n}\n')
    assert _namespace_uses(direct) == []
    assert _namespace_uses(chained) == []


def test_using_namespace_without_its_header_fails(tmp_path):
    report = _report(tmp_path, '#include "Kinds/Defined.h"\n\nusing namespace Skip;\n')
    assert _namespace_uses(report) == [("Skip", 3)]


def test_a_namespace_the_file_declares_itself_is_in_view(tmp_path):
    report = _report(tmp_path, 'namespace Skip\n{\n\tvoid Report() {}\n}\n\nvoid Use()\n{\n\tSkip::Report();\n}\n')
    assert _namespace_uses(report) == []


def test_a_namespace_named_only_in_a_comment_or_a_string_is_not_a_use(tmp_path):
    report = _report(tmp_path, '// Skip::Report is not called here.\n/* Nor Skip::Report. */\n'
                               'const char* Words = "Skip::Report";\n')
    assert _namespace_uses(report) == []


def test_engine_std_and_inner_namespaces_are_never_flagged(tmp_path):
    """`UE` is declared in a project header in this tree and is still never the project's; `std` and `FMath` are
    declared in no project header; `Outer::Skip::` is not a use of the project's `Skip`."""
    report = _report(tmp_path, '#include "Kinds/Defined.h"\n\nvoid Use()\n{\n\tUE::Helper();\n'
                               '\tauto Moved = std::move(1);\n\tFMath::Abs(1);\n\tOuter::Skip::Report();\n}\n')
    assert _namespace_uses(report) == []
    assert "UE" not in check_includes.Index(tmp_path / "Source").namespaces


def test_a_namespace_failure_sets_the_exit_code_and_is_counted(tmp_path, capsys):
    source, cpp = _tree(tmp_path, '#include "Kinds/Defined.h"\n\nvoid Use()\n{\n\tSkip::Report();\n}\n')
    assert check_includes.main([str(cpp)], source=source) == 1
    printed = capsys.readouterr().out
    assert "FAILS: namespace Skip on line(s) 5; declared in Mod/Kinds/Skip.h" in printed
    assert " 0 type(s) used that the file cannot see, 1 namespace(s) used that the file cannot see" in printed


def test_no_project_namespace_is_declared_in_more_than_one_header():
    """A namespace counts as reached through ANY header declaring it, which is exact only while each is declared in one
    header: reaching one of two would not say which members are in view. If this fails, index the members instead."""
    index = check_includes.Index()
    assert index.namespaces, "no project namespace was found, so this pins nothing"
    several = {name: index.where(name, namespace=True) for name, keys in index.namespaces.items() if len(keys) > 1}
    assert not several, several


BOSS_FLOOR_TESTS = check_includes.SOURCE / "Cataclysm" / "Tests" / "CataclysmBossFloorTests.cpp"
SKIP_INCLUDE = re.compile(r'^#include "Tests/CataclysmTestSkip\.h"\r?\n', re.M)
SKIP_CALL = re.compile(r"(?<![\w:])CataclysmTestSkip\s*::")


def test_the_boss_floor_tests_without_the_skip_header_are_flagged_on_every_call(tmp_path):
    """The real file, copied, with its `Tests/CataclysmTestSkip.h` include taken out of the COPY only. It must be
    flagged on exactly the lines calling `CataclysmTestSkip::`, worked out from the copy, and on at least one, so the
    test cannot pass on an empty list if the file ever stops using the helper. The unmodified copy passes."""
    real = BOSS_FLOOR_TESTS.read_text(encoding="utf-8")
    assert len(SKIP_INCLUDE.findall(real)) == 1, "the boss floor tests no longer include the skip header once"
    index = check_includes.Index()

    whole = tmp_path / "whole" / BOSS_FLOOR_TESTS.name
    whole.parent.mkdir()
    whole.write_text(real, encoding="utf-8")
    assert _namespace_uses(index.check(whole)) == []

    cut = tmp_path / "cut" / BOSS_FLOOR_TESTS.name
    cut.parent.mkdir()
    cut.write_text(SKIP_INCLUDE.sub("", real), encoding="utf-8")
    calls = [number for number, line in enumerate(check_includes.strip(cut.read_text(encoding="utf-8")).splitlines(), 1)
             if SKIP_CALL.search(line)]
    assert calls, "the boss floor tests no longer call CataclysmTestSkip::, so this case checks nothing"
    flagged = _namespace_uses(index.check(cut))
    assert flagged == [("CataclysmTestSkip", number) for number in calls]
