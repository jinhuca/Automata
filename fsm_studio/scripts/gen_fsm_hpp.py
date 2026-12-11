#!/usr/bin/env python3
"""Generate the header-only twins (.hpp) from the C++20 module sources (.ixx).

Each `.ixx` under src/ (the C++20 module) is the single source of truth. Its
`.hpp` twin exists ONLY so the Qt/MinGW consumers (fsm_visualizer) can use the
exact same code without C++ modules / `import std`, which that toolchain can't
rely on.

Do not edit any generated .hpp by hand -- edit the matching .ixx and run this
script. The transform is mechanical: drop `export module <name>;`, drop every
`import ...;` line (replaced by the per-module #include block below), strip the
`export` keyword, and prepend the header preamble.

Usage:
  py -I scripts/gen_fsm_hpp.py           # (re)generate every twin
  py -I scripts/gen_fsm_hpp.py --check   # exit 1 if any twin is stale (CI / pre-commit)
"""
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parent.parent

# Every module interface and its generated header-only twin. Each `includes`
# entry is emitted verbatim after `#include ` in the twin, replacing the module's
# `import std;` / `import fsm.*;` lines:
#   "<ranges>"    -> #include <ranges>        (a std facility the module uses)
#   "\"Foo.h\""   -> #include "Foo.h"         (a sibling twin the module imports)
# When you add a std facility or a sibling `import` to an .ixx, add the matching
# header here. Order within a module follows the order of this list.
MODULES = [
    {
        "name": "fsm",
        "ixx": ROOT / "src" / "fsm" / "fsm.ixx",
        "hpp": ROOT / "src" / "fsm" / "fsm.hpp",
        "includes": [
            "<concepts>",
            "<functional>",
            "<map>",
            "<ranges>",
            "<set>",
            "<utility>",
            "<vector>",
        ],
    },
    {
        "name": "fsm.core.text",
        "ixx": ROOT / "src" / "core" / "text" / "fsmtext.ixx",
        "hpp": ROOT / "src" / "core" / "text" / "FsmText.h",
        "includes": [
            "<algorithm>",
            "<cctype>",
            "<string>",
            "<string_view>",
            "<vector>",
        ],
    },
    {
        "name": "fsm.definition",
        "ixx": ROOT / "src" / "core" / "fsmdefinition.ixx",
        "hpp": ROOT / "src" / "core" / "FsmDefinition.h",
        "includes": [
            "<format>",
            "<map>",
            "<set>",
            "<string>",
            "<unordered_map>",
            "<vector>",
            '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.derivation",
        "ixx": ROOT / "src" / "core" / "derivation.ixx",
        "hpp": ROOT / "src" / "core" / "Derivation.h",
        "includes": [
            "<string>",
            "<vector>",
            '"FsmDefinition.h"',
        ],
    },
    {
        "name": "fsm.machine",
        "ixx": ROOT / "src" / "core" / "fsmmachine.ixx",
        "hpp": ROOT / "src" / "core" / "FsmMachine.h",
        "includes": [
            "<algorithm>",
            "<format>",
            "<functional>",
            "<set>",
            "<string>",
            "<vector>",
            '"fsm.hpp"',
            '"FsmDefinition.h"',
        ],
    },
    {
        "name": "fsm.convert",
        "ixx": ROOT / "src" / "core" / "fsmconvert.ixx",
        "hpp": ROOT / "src" / "core" / "FsmConvert.h",
        "includes": [
            "<format>", "<map>", "<queue>", "<set>", "<string>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.equiv",
        "ixx": ROOT / "src" / "core" / "fsmequiv.ixx",
        "hpp": ROOT / "src" / "core" / "FsmEquiv.h",
        "includes": [
            "<map>", "<queue>", "<set>", "<string>", "<vector>",
            '"FsmDefinition.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.toregex",
        "ixx": ROOT / "src" / "core" / "fsmtoregex.ixx",
        "hpp": ROOT / "src" / "core" / "FsmToRegex.h",
        "includes": [
            "<format>", "<map>", "<set>", "<string>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.minimize",
        "ixx": ROOT / "src" / "core" / "fsmminimize.ixx",
        "hpp": ROOT / "src" / "core" / "FsmMinimize.h",
        "includes": [
            "<algorithm>", "<cstddef>", "<format>", "<map>", "<queue>", "<set>",
            "<string>", "<unordered_map>", "<vector>",
            '"Derivation.h"', '"FsmDefinition.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.exercise",
        "ixx": ROOT / "src" / "core" / "fsmexercise.ixx",
        "hpp": ROOT / "src" / "core" / "FsmExercise.h",
        "includes": [
            "<cstdint>", "<format>", "<random>", "<string>", "<vector>",
            '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.grammar",
        "ixx": ROOT / "src" / "core" / "fsmgrammar.ixx",
        "hpp": ROOT / "src" / "core" / "FsmGrammar.h",
        "includes": [
            "<algorithm>", "<cctype>", "<cstddef>", "<format>", "<map>", "<set>",
            "<string>", "<string_view>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.regex",
        "ixx": ROOT / "src" / "core" / "fsmregex.ixx",
        "hpp": ROOT / "src" / "core" / "FsmRegex.h",
        "includes": [
            "<cctype>", "<cstddef>", "<format>", "<set>", "<string>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"',
        ],
    },
    {
        "name": "fsm.nerode",
        "ixx": ROOT / "src" / "core" / "fsmnerode.ixx",
        "hpp": ROOT / "src" / "core" / "FsmNerode.h",
        "includes": [
            "<algorithm>", "<format>", "<functional>", "<set>", "<string>",
            "<unordered_map>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"',
        ],
    },
    {
        "name": "fsm.transduce",
        "ixx": ROOT / "src" / "core" / "fsmtransduce.ixx",
        "hpp": ROOT / "src" / "core" / "FsmTransduce.h",
        "includes": [
            "<algorithm>", "<format>", "<map>", "<queue>", "<set>", "<string>",
            "<unordered_map>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.codecs",
        "ixx": ROOT / "src" / "core" / "fsmcodecs.ixx",
        "hpp": ROOT / "src" / "core" / "FsmCodecs.h",
        "includes": [
            "<algorithm>", "<cmath>", "<format>", "<map>", "<regex>", "<set>",
            "<sstream>", "<string>", "<unordered_map>", "<utility>", "<vector>",
            '"FsmDefinition.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.analyze",
        "ixx": ROOT / "src" / "core" / "fsmanalyze.ixx",
        "hpp": ROOT / "src" / "core" / "FsmAnalyze.h",
        "includes": [
            "<algorithm>", "<deque>", "<limits>", "<map>", "<queue>", "<set>",
            "<string>", "<unordered_map>", "<utility>", "<vector>",
            '"FsmDefinition.h"', '"FsmMinimize.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.closure",
        "ixx": ROOT / "src" / "core" / "fsmclosure.ixx",
        "hpp": ROOT / "src" / "core" / "FsmClosure.h",
        "includes": [
            "<format>", "<map>", "<queue>", "<set>", "<string>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"FsmConvert.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.handout",
        "ixx": ROOT / "src" / "core" / "fsmhandout.ixx",
        "hpp": ROOT / "src" / "core" / "FsmHandout.h",
        "includes": [
            "<string>", "<vector>",
            '"FsmDefinition.h"', '"FsmAnalyze.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.pump",
        "ixx": ROOT / "src" / "core" / "fsmpump.ixx",
        "hpp": ROOT / "src" / "core" / "FsmPump.h",
        "includes": [
            "<algorithm>", "<format>", "<map>", "<queue>", "<set>", "<string>",
            "<unordered_map>", "<utility>", "<vector>",
            '"FsmDefinition.h"', '"FsmAnalyze.h"', '"FsmConvert.h"', '"text/FsmText.h"',
        ],
    },
    {
        "name": "fsm.learn",
        "ixx": ROOT / "src" / "core" / "fsmlearn.ixx",
        "hpp": ROOT / "src" / "core" / "FsmLearn.h",
        "includes": [
            "<format>", "<set>", "<string>", "<unordered_map>", "<vector>",
            '"FsmDefinition.h"', '"Derivation.h"', '"FsmAnalyze.h"', '"FsmEquiv.h"',
            '"text/FsmText.h"',
        ],
    },
]

# Shared comment banner + a guard that fails early with a clear message on a
# too-old GNU toolchain (the twins use C++20 concepts/ranges and C++23 <format>)
# instead of a wall of errors.
_BANNER = """\
#pragma once

// ============================================================================
// GENERATED FILE -- DO NOT EDIT.
// Header-only twin of {ixx_name} (the C++20 module), produced by
// scripts/gen_fsm_hpp.py. {ixx_name} is the source of truth: edit it and re-run
//   py -I scripts/gen_fsm_hpp.py
// This header exists so CMake/Qt consumers (e.g. fsm_visualizer) can use the
// same code without C++ modules / `import std`.
// ============================================================================

// Fail early with a clear message on a too-old toolchain (e.g. the MinGW 8.1
// kit) instead of a wall of errors.
#if defined(__GNUC__) && !defined(__clang__) && (__GNUC__ < 11)
#  error "This header requires a C++20 compiler (GCC >= 11). Point the MinGW kit at the Qt 6.12 bundled MinGW 13.1.0, not MinGW 8.1."
#endif
"""

_EXPORT_PREFIX = re.compile(r"^(\s*)export\s+")


def preamble(ixx_name: str, includes: list[str]) -> str:
    """The fixed block emitted in place of `export module <name>; import ...;`."""
    lines = [_BANNER.format(ixx_name=ixx_name), ""]
    lines += [f"#include {inc}" for inc in includes]
    return "\n".join(lines) + "\n"


def transform(ixx_text: str, ixx_name: str, includes: list[str]) -> str:
    """Turn the module source into the equivalent header text (LF line endings)."""
    body_lines = []
    for line in ixx_text.splitlines():
        stripped = line.strip()
        if stripped.startswith("export module "):
            continue  # module declaration has no header equivalent
        if stripped.startswith("import "):
            continue  # `import std;` / `import fsm.*;` -> the #include block above
        line = _EXPORT_PREFIX.sub(r"\1", line, count=1)  # `export namespace` -> `namespace`
        body_lines.append(line)

    body = "\n".join(body_lines).lstrip("\n")           # drop blank lines left at the top
    return preamble(ixx_name, includes) + "\n" + body.rstrip("\n") + "\n"


def _detect_eol(path: pathlib.Path) -> str:
    """Working-tree line ending of `path` (so the generated header matches its
    sibling and doesn't churn under git's autocrlf). Defaults to LF."""
    if path.exists():
        data = path.read_bytes()
        if b"\r\n" in data:
            return "\r\n"
    return "\n"


def _expected(mod: dict) -> str:
    return transform(
        mod["ixx"].read_text(encoding="utf-8"), mod["ixx"].name, mod["includes"]
    )


def main(argv) -> int:
    check_only = "--check" in argv[1:]

    missing = [m for m in MODULES if not m["ixx"].exists()]
    if missing:
        for m in missing:
            print(f"error: {m['ixx']} not found", file=sys.stderr)
        return 2

    stale = []
    for mod in MODULES:
        expected = _expected(mod)
        hpp = mod["hpp"]
        if check_only:
            # Compare by lines so a CRLF/LF difference (git autocrlf) is not a
            # false mismatch -- only the actual text content matters.
            current = hpp.read_text(encoding="utf-8") if hpp.exists() else ""
            if current.splitlines() == expected.splitlines():
                print(f"ok: {hpp.name} is in sync with {mod['ixx'].name}")
            else:
                stale.append(mod)
                print(
                    f"error: {hpp.relative_to(ROOT)} is STALE relative to "
                    f"{mod['ixx'].relative_to(ROOT)}.\n"
                    f"       Regenerate it with:  py -I scripts/gen_fsm_hpp.py",
                    file=sys.stderr,
                )
            continue

        # Write with the sibling module's line ending (keeps the two consistent).
        hpp.parent.mkdir(parents=True, exist_ok=True)
        eol = _detect_eol(mod["ixx"])
        with open(hpp, "w", encoding="utf-8", newline="") as f:
            f.write(expected.replace("\n", eol))
        print(
            f"wrote {hpp.relative_to(ROOT)} from {mod['ixx'].relative_to(ROOT)} "
            f"({'CRLF' if eol == chr(13) + chr(10) else 'LF'})"
        )

    return 1 if stale else 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
