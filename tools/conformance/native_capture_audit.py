#!/usr/bin/env python3
"""Fails when a native-function lambda captures a JsValue without the payload.

Why this exists
---------------
A `JsValue` inside a `std::function` is a handle the collector cannot find:
`Heap::count_value` only walks references stored in cells, scopes, property
tables and `Extra::captured`, while the lambda's own copy is counted by
`JsValue::retain()` into `handle_count` and never matched by `gc_seen`.
The root test is `handle_count != gc_seen`, so one invisible copy roots the
value for as long as the function value lives — and a function stored on the
object it captures is a cycle neither side can ever drop (Phase 168 finding
173, Phase 765's `preventDefault`, and the `js_bind_this` wrapper this audit
was re-run for).

What it checks
--------------
Every `make_native_function([...])` site in `src/` and `include/` whose
capture list names a variable declared as `JsValue` in the same file must
have a `set_payload_captured` call right after the function is built. A site
that keeps no JsValue in the lambda (reading `JsValue::current_captured()`
at call time instead) passes without a payload call, because there is no
invisible handle to count.

What it does not check
----------------------
* `set_timeout` / `post_task` / `post_microtask` lambdas: a queued task or a
  pending timer holds its JsValue until it runs or is cleared, and the queue
  and the timer registry are destroyed with the loop — temporary ownership,
  which the row's Phase 363 answer already measured flat.
* Captures whose declaration is `auto` and deduces to a JsValue: the audit
  is static and name-based; it finds the pattern where the type is written
  down, which is where every violation so far has lived.
* By-reference captures of locals into long-lived functions (a lifetime bug,
  not a root bug).

Usage
-----
    python3 tools/conformance/native_capture_audit.py
    python3 tools/conformance/native_capture_audit.py --verbose

Exit status: 0 when every JsValue capture is registered or removed, 1
otherwise.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SCAN_DIRS = ("src", "include")

# make_native_function( [ captures ]
CALL_RE = re.compile(r"make_native_function\(\s*\[([^\]]*)\]", re.DOTALL)

# JsValue name / const JsValue& name, at a declaration position.
DECL_RE = re.compile(r"\b(?:const\s+)?JsValue\s*(?:&\s*)?([A-Za-z_]\w*)\s*[=;,)]")

# How far after the call a set_payload_captured on the built value may sit.
# Call sites build the value, register the payload, then store it; 800 bytes
# covers every current site with room to spare.
PAYLOAD_WINDOW = 800


def split_captures(capture_list: str) -> list[str]:
    """Split a capture list on top-level commas, keeping initializer text."""
    parts: list[str] = []
    depth = 0
    current = ""
    for ch in capture_list:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append(current)
            current = ""
        else:
            current += ch
    if current.strip():
        parts.append(current)
    return [p.strip() for p in parts if p.strip()]


def capture_name(capture: str) -> str | None:
    """The captured identifier: `x`, `x = expr`, `x = std::move(x)` -> `x`."""
    name = re.split(r"[=.]", capture)[0].strip().replace("&", "").replace("*", "")
    return name if re.fullmatch(r"[A-Za-z_]\w*", name) else None


def audit_file(path: Path, verbose: bool) -> list[str]:
    src = path.read_text(errors="replace")
    declared_js = set(DECL_RE.findall(src))
    violations: list[str] = []
    site_count = 0
    for match in CALL_RE.finditer(src):
        captures = split_captures(match.group(1))
        if not captures:
            continue
        site_count += 1
        names = [n for n in (capture_name(c) for c in captures) if n]
        js_captured = [n for n in names if n in declared_js]
        if not js_captured:
            continue
        after = src[match.end():match.end() + PAYLOAD_WINDOW]
        if "set_payload_captured" in after:
            if verbose:
                line = src[:match.start()].count("\n") + 1
                print(f"  ok   {path.relative_to(ROOT)}:{line}: {js_captured} (payload)")
            continue
        line = src[:match.start()].count("\n") + 1
        violations.append(
            f"{path.relative_to(ROOT)}:{line}: captures {', '.join(js_captured)} "
            f"by value with no set_payload_captured"
        )
    if verbose and site_count:
        print(f"  {path.relative_to(ROOT)}: {site_count} capturing sites scanned")
    return violations


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--verbose", action="store_true",
                        help="list every site scanned, not only violations")
    args = parser.parse_args()

    files = [
        p
        for directory in SCAN_DIRS
        for p in sorted((ROOT / directory).rglob("*"))
        if p.suffix in (".cpp", ".hpp")
    ]
    violations: list[str] = []
    for path in files:
        violations.extend(audit_file(path, args.verbose))

    if violations:
        print("native-capture audit: JsValue captures the collector cannot count")
        for violation in violations:
            print(f"  {violation}")
        return 1
    print(f"native-capture audit: clean ({len(files)} files, "
          "every JsValue capture registered or removed)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
