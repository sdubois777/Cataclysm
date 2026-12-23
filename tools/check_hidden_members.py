"""Find a local variable or parameter that has the name of a data member of its own class (compiler warning C4458).

    python tools/check_hidden_members.py          # every .cpp under game/Source; exits 1 on a finding

WHY THIS EXISTS. The Unreal build treats C4458, "declaration of 'X' hides class member", as an error, and it has
cost a build seven times. Three hid an ENGINE member the class inherits:
- `APawn* Pawn` in `ACataclysmEnemyController` (AController::Pawn, 935374d9c);
- `for (UMeshComponent* Mesh : Meshes)` in `ACataclysmEnemyCharacter` (ACharacter::Mesh, f2ce215db, window ghost-w1);
- a `Character` local.
Four hid one of THIS PROJECT's members: GearGrid, ReachCm, Stream and a held slot. The Python suite reads C++ as text,
so it can see this without the machine.

WHAT IT READS.
- Every class and struct defined in a header under game/Source: its bases and its data members.
- For a base that is an engine class, `tools/engine_base_members.json`: the data members of the engine classes this
  project's classes derive from, written from the UE 5.9.0 headers by `tools/list_engine_base_members.py`.
- In every .cpp, each member-function definition, `Ret AClass::Method(params) { ... }`, at file level (namespace
  braces do not count): its parameters, the locals declared in its body, and its lambdas' parameters.
- A name declared there that is a data member of the class, of a project base, or of an engine base is a finding.
  Private members count: AController::Pawn and ACharacter::Mesh are both private and both warned.

WHAT IT DOES NOT DO, printed with every run (LIMITS below).
"""

from __future__ import annotations

import dataclasses
import json
import pathlib
import re
import sys

REPO_ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = REPO_ROOT / "game" / "Source"
ENGINE_MEMBERS = REPO_ROOT / "tools" / "engine_base_members.json"

LIMITS = ("Not read: functions defined inside a header, a class template's members, names made by macros, a second "
          "name in one declaration (`int32 A = 0, B = 0;` reads A only), structured bindings, a non-static overload "
          "of a function that also has a static one, and members of an engine base class missing from "
          "tools/engine_base_members.json (named above when any).")

KEYWORDS = {"return", "delete", "new", "throw", "else", "case", "goto", "co_return", "co_yield", "co_await", "sizeof",
            "typename", "using", "namespace", "operator", "default", "do", "if", "for", "while", "switch", "break",
            "continue", "template", "public", "protected", "private", "friend", "typedef", "static_assert", "alignof",
            "decltype", "noexcept", "this", "true", "false", "nullptr", "and", "or", "not", "check", "ensure",
            "checkf", "ensureMsgf", "verify"}
BUILTIN_TYPES = {"int", "unsigned", "signed", "short", "long", "char", "float", "double", "bool", "void", "auto",
                 "const", "volatile", "static", "constexpr", "inline", "mutable", "struct", "class", "enum", "union"}


def without_comments(text: str) -> str:
    """`text` with every `//` and `/* */` comment removed, read in order so a string literal is skipped whole.

    A line comment ends before its newline; a block comment becomes its newlines, or one space, so line numbers and
    the separation of the tokens either side are kept.
    """
    out, index, length = [], 0, len(text)
    while index < length:
        char = text[index]
        pair = text[index:index + 2]
        if pair == "//":
            end = text.find("\n", index)
            index = length if end == -1 else end
        elif pair == "/*":
            end = text.find("*/", index + 2)
            end = length if end == -1 else end + 2
            out.append("\n" * text.count("\n", index, end) or " ")
            index = end
        elif char in "\"'":
            end = index + 1
            while end < length and text[end] != char and text[end] != "\n":
                end += 2 if text[end] == "\\" else 1
            out.append(char + " " * max(0, end - index - 1) + char)
            index = end + 1
        else:
            out.append(char)
            index += 1
    return "".join(out)


def without_preprocessor(text: str) -> str:
    """Every preprocessor line blanked, a `\\`-continued one whole; line breaks kept."""
    lines = text.split("\n")
    out, continuing = [], False
    for line in lines:
        if continuing or line.lstrip().startswith("#"):
            continuing = line.rstrip().endswith("\\")
            out.append("")
        else:
            out.append(line)
    return "\n".join(out)


def prepared(text: str) -> str:
    return without_preprocessor(without_comments(text.replace("\r\n", "\n")))


def matching(text: str, open_index: int, opening: str = "{", closing: str = "}") -> int:
    """The index just past the bracket that closes the one at `open_index`."""
    depth, index = 0, open_index
    while index < len(text):
        if text[index] == opening:
            depth += 1
        elif text[index] == closing:
            depth -= 1
            if depth == 0:
                return index + 1
        index += 1
    return len(text)


_CLASS = re.compile(r"\b(class|struct)\s+(?:\w+_API\s+)?([A-Z]\w*)\s*(?:final\s*)?(:[^;{()]*)?\{")
_MACRO_CALL = re.compile(r"\b[A-Z][A-Z0-9_]+\s*\(")
_ACCESS = re.compile(r"\b(?:public|protected|private)\s*:(?!:)")


def class_blocks(text: str):
    """(name, [base names], body) of every class or struct with a body in prepared `text`, nested ones included."""
    for found in _CLASS.finditer(text):
        if re.search(r"\benum\s*$", text[:found.start()]):
            continue
        bases = []
        if found.group(3):
            for part in found.group(3)[1:].split(","):
                words = re.findall(r"[A-Za-z_]\w*", re.sub(r"<.*", "", part))
                words = [word for word in words if word not in ("public", "protected", "private", "virtual")]
                if words:
                    bases.append(words[-1])
        end = matching(text, found.end() - 1)
        yield found.group(2), bases, text[found.end():end - 1]


def _declared_names(statement: str) -> list[str]:
    """The data member names one class-level statement declares, or none."""
    statement = _ACCESS.sub(" ", statement)
    while True:
        call = _MACRO_CALL.search(statement)
        if not call:
            break
        statement = statement[:call.start()] + " " + statement[matching(statement, call.end() - 1, "(", ")"):]
    statement = re.sub(r"\b[A-Z][A-Z0-9_]*_API\b", " ", statement).strip()
    if not statement:
        return []
    statement = re.sub(r"^(class|struct)\s+(?=\w+\s*[*&])", "", statement)
    if re.match(r"(using|typedef|friend|enum|class|struct|union|template|static_assert|namespace|operator)\b",
                statement) or "(" in statement or "operator" in statement:
        return []
    statement = statement.split("=")[0]
    statement = re.sub(r":\s*\d+\s*$", "", statement)
    statement = re.sub(r"\[[^\]]*\]", "", statement).strip()
    parts, depth, current = [], 0, ""
    for char in statement:
        depth += {"<": 1, ">": -1}.get(char, 0)
        if char == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += char
    parts.append(current)
    names = []
    first = re.match(r"^(?:(?:static|mutable|const|constexpr|inline|volatile)\s+)*(.*?[\w>*&])[\s*&]+([A-Za-z_]\w*)\s*$",
                     parts[0].strip(), re.S)
    if not first or first.group(2) in BUILTIN_TYPES:
        return []
    names.append(first.group(2))
    for extra in parts[1:]:
        found = re.search(r"([A-Za-z_]\w*)\s*$", extra)
        if found:
            names.append(found.group(1))
    return names


def _statements(body: str):
    """(statement, before_a_brace, text after the brace block) for each statement directly in a class body."""
    statement, index = "", 0
    while index < len(body):
        char = body[index]
        if char == "{":
            end = matching(body, index)
            yield statement, True, body[end:]
            statement, index = "", end
            continue
        if char == ";":
            yield statement, False, ""
            statement = ""
        else:
            statement += char
        index += 1


def data_members(body: str) -> set[str]:
    """The data members declared directly in a class body (prepared text), not in a nested type or a function."""
    names: set[str] = set()
    for statement, before_a_brace, after in _statements(body):
        head = _ACCESS.sub(" ", statement).strip()
        if not before_a_brace:
            names.update(_declared_names(statement))
        elif head and "(" not in head and not re.match(r"(class|struct|enum|union|namespace)\b", head):
            names.update(_declared_names(statement))   # a member with a brace initialiser
        elif head and re.match(r"(class|struct|enum|union)\b", head):
            # `struct FInner { ... } Inner;` declares a member after the body.
            follows = re.match(r"\s*([A-Za-z_]\w*)\s*;", after)
            if follows:
                names.add(follows.group(1))
    return names


def static_functions(body: str) -> set[str]:
    """The names of the static member functions declared directly in a class body (prepared text).

    THE COMPILER DOES NOT RAISE C4458 IN A STATIC MEMBER FUNCTION, which has no object whose member a local could
    hide. Measured, not assumed: the first calibration over development, which builds with C4458 as an error, found
    38 locals and parameters named after a member, every one in a function declared `static` (the actors' `Spawn`
    and `Fire` factories, `UCataclysmSkillTemplate::LeaveAZoneFor`'s `SkillTags`).
    """
    names = set()
    for statement, _, _ in _statements(body):
        head = _ACCESS.sub(" ", statement)
        while True:
            call = re.search(r"\b(?:UFUNCTION|UE_DEPRECATED|UE_API|[A-Z][A-Z0-9_]*_API)\s*\(", head)
            if not call:
                break
            head = head[:call.start()] + " " + head[matching(head, call.end() - 1, "(", ")"):]
        found = re.search(r"\bstatic\b[^()]*?\b(~?[A-Za-z_]\w*)\s*\(", head)
        if found:
            names.add(found.group(1))
    return names


@dataclasses.dataclass(frozen=True)
class Finding:
    path: pathlib.Path
    line: int
    owner: str
    function: str
    name: str
    where: str       # which class in the chain holds the member


@dataclasses.dataclass
class Scan:
    findings: list[Finding]
    bodies: int
    declarations: int
    files: int
    uncovered_engine_bases: dict[str, set[str]]
    static_bodies: int = 0

    def summary(self) -> str:
        uncovered = "; ".join(f"{base} (under {', '.join(sorted(owners)[:3])}"
                              f"{' and more' if len(owners) > 3 else ''})"
                              for base, owners in sorted(self.uncovered_engine_bases.items()))
        return (f"{self.files} .cpp file(s), {self.bodies} member-function bodies read ({self.static_bodies} static "
                f"ones not read: the compiler does not warn there), {self.declarations} "
                f"parameter and local declarations found, {len(self.findings)} hiding a class member. Engine bases not "
                f"in the member list: {uncovered or 'none'}. {LIMITS}")


class Classes:
    """Every project class's bases and data members, and the engine list, with each chain's members by class."""

    def __init__(self, source: pathlib.Path = SOURCE, engine: dict | None = None) -> None:
        self.bases: dict[str, list[str]] = {}
        self.members: dict[str, set[str]] = {}
        self.statics: dict[str, set[str]] = {}
        for header in sorted(source.rglob("*.h")):
            text = prepared(header.read_text(encoding="utf-8", errors="replace"))
            for name, bases, body in class_blocks(text):
                self.bases.setdefault(name, bases)
                self.members.setdefault(name, set()).update(data_members(body))
                self.statics.setdefault(name, set()).update(static_functions(body))
        if engine is None:
            engine = json.loads(ENGINE_MEMBERS.read_text(encoding="utf-8"))
        self.engine = engine
        self.uncovered: dict[str, set[str]] = {}

    def chain(self, name: str) -> dict[str, str]:
        """{member name: the class that declares it} for `name` and every base above it, nearest first."""
        held: dict[str, str] = {}
        seen: set[str] = set()
        stack = [name]
        while stack:
            current = stack.pop(0)
            if current in seen:
                continue
            seen.add(current)
            if current in self.members:
                for member in self.members[current]:
                    held.setdefault(member, current)
                stack.extend(self.bases.get(current, []))
            elif current in self.engine:
                for member in self.engine[current]["members"]:
                    held.setdefault(member, current)
                if self.engine[current]["parent"]:
                    stack.append(self.engine[current]["parent"])
            elif current not in ("UObject",) and not current.startswith("I") and current[:1] in "AU":
                self.uncovered.setdefault(current, set()).add(name)
        return held


_DEFINITION = re.compile(r"\b(?:(\w+)::)?(\w+)::(~?\w+)\s*\(")
_TYPE = r"(?:\w+::)*\w+(?:\s*<[^;{}()]*?>)?(?:\s*::\s*\w+)*"
# A DECLARATION STARTS A STATEMENT: after `;`, `{` or `}`, or as the first thing in a `for`, `if`, `while` or `switch`
# condition. Never at a bare line start: a continued expression, `Speed * ShortestWorthwhileRoamLegSeconds;`, reads
# as `Speed* Name;` there (the first calibration's finding in `ACataclysmEnemyController::Roam`). It is followed by `=`
# and never `==`: `bA && LastBlowAt == Now` read as `bA&& LastBlowAt =` (`FCataclysmHitLog::DeathClause`).
_LOCAL = re.compile(r"(?:[;{}]|\bfor\s*\(|\bif\s*\(|\bwhile\s*\(|\bswitch\s*\()\s*"
                    r"(?:(?:const|static|constexpr|volatile)\s+)*(" + _TYPE + r")\s*((?:\*\s*|&&?\s*|const\s+)*)"
                    r"\b([A-Za-z_]\w*)\s*(?==(?!=)|;|\(|\{|:(?!:)|,|\[)")


def parameter_names(parameters: str) -> list[str]:
    names = []
    parts, depth, current = [], 0, ""
    for char in parameters:
        depth += {"<": 1, ">": -1, "(": 1, ")": -1}.get(char, 0)
        if char == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += char
    parts.append(current)
    for part in parts:
        part = re.sub(r"\[[^\]]*\]", "", part.split("=")[0]).strip()
        found = re.match(r"^(.*?[\w>*&])[\s*&]+([A-Za-z_]\w*)$", part, re.S)
        if found and found.group(2) not in BUILTIN_TYPES and found.group(1).strip() not in ("const", "volatile"):
            names.append(found.group(2))
    return names


def local_names(body: str) -> list[tuple[int, str]]:
    """(offset, name) of each local and lambda parameter declared in a function body (prepared text)."""
    found = []
    for match in _LOCAL.finditer(body):
        kind, name = match.group(1), match.group(3)
        first = re.match(r"\w+", kind).group(0)
        if first in KEYWORDS or name in KEYWORDS or name in BUILTIN_TYPES:
            continue
        if "&&" in match.group(2) and kind != "auto":
            continue   # `bA && B(...)` is a condition; only `auto&& Name` declares with `&&`
        found.append((match.start(3), name))
    for lambda_open in re.finditer(r"\]\s*\(", body):
        close = matching(body, lambda_open.end() - 1, "(", ")")
        offset = lambda_open.end()
        for name in parameter_names(body[offset:close - 1]):
            found.append((offset, name))
    return found


def definitions(text: str):
    """(owner, function, parameters, body, offset of body) of every member-function definition at file level."""
    # FILE LEVEL: brace depth 0, where a namespace's own braces do not count.
    namespace_closes: list[int] = []
    level = []
    depth = 0
    for position, char in enumerate(text):
        level.append(depth)
        if char == "{":
            if re.search(r"\bnamespace(\s+\w+)?\s*$", text[max(0, position - 80):position]):
                namespace_closes.append(matching(text, position) - 1)
            else:
                depth += 1
        elif char == "}":
            if namespace_closes and position == namespace_closes[-1]:
                namespace_closes.pop()
            else:
                depth -= 1
    for found in _DEFINITION.finditer(text):
        if level[found.start()] != 0:
            continue
        owner, function = found.group(2), found.group(3)
        close = matching(text, found.end() - 1, "(", ")")
        rest = re.match(r"\s*(?:const\s*)?(?:noexcept\s*)?(?:override\s*)?(?:final\s*)?", text[close:])
        brace = close + rest.end()
        if text[brace:brace + 1] == ":" and text[brace:brace + 2] != "::":
            # A CONSTRUCTOR'S INITIALISER LIST: `: A(1), B{2}, Super(X)`. Skip each name and its bracketed value;
            # the first `{` with no name in front of it is the body.
            brace += 1
            while True:
                item = re.match(r"[\s,]*[\w:<>]+\s*([({])", text[brace:])
                if not item:
                    break
                opening = brace + item.end() - 1
                brace = matching(text, opening, text[opening], ")" if text[opening] == "(" else "}")
            brace += len(text[brace:]) - len(text[brace:].lstrip())
        if text[brace:brace + 1] != "{":
            continue
        end = matching(text, brace)
        yield owner, function, text[found.end():close - 1], text[brace + 1:end - 1], brace + 1, found.start()


def scan(source: pathlib.Path = SOURCE, classes: Classes | None = None, files=None) -> Scan:
    classes = classes or Classes(source)
    findings: list[Finding] = []
    bodies = declarations = statics = 0
    files = sorted(source.rglob("*.cpp")) if files is None else files
    for path in files:
        raw = path.read_text(encoding="utf-8", errors="replace")
        text = prepared(raw)
        for owner, function, parameters, body, offset, start in definitions(text):
            if owner not in classes.members:
                continue
            if function in classes.statics.get(owner, ()):
                statics += 1
                continue
            bodies += 1
            held = classes.chain(owner)
            names = [(start, name) for name in parameter_names(parameters)]
            names += [(offset + at, name) for at, name in local_names(body)]
            declarations += len(names)
            for at, name in names:
                if name in held:
                    findings.append(Finding(path, text.count("\n", 0, at) + 1, owner, function, name, held[name]))
    return Scan(findings, bodies, declarations, len(files), classes.uncovered, statics)


def main(argv: list[str] | None = None) -> int:
    result = scan()
    for finding in result.findings:
        shown = finding.path.relative_to(REPO_ROOT).as_posix()
        print(f"{shown}:{finding.line}: {finding.owner}::{finding.function} declares {finding.name}, which hides "
              f"{finding.where}::{finding.name}")
    print(result.summary())
    return 1 if result.findings else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
