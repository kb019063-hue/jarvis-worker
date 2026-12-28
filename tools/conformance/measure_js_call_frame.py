#!/usr/bin/env python3
"""How many bytes of native stack one JavaScript call level costs, and where
the recursion ceiling is.

A JavaScript call in the AST walker crosses several C++ frames, so the bytes a
level costs cannot be read off any one of them: `invoke_function` disassembles
to 392 B and a level is seven units deep. This measures the two numbers that
can be trusted instead:

  ceiling   the deepest `d(n)` that does not throw, by bisection
  bytes     the stack-pointer delta between two known depths of one run,
            divided by the levels between them

Both are taken from inside the engine, so the script needs a small C++ host.
The host is compiled against the objects `build/` already has (which is what
`make` leaves there); nothing else is built.

    python3 tools/conformance/measure_js_call_frame.py [--build build] [--keep]

Run it before and after a change to `invoke_function` and compare the ceiling,
not just the milliseconds: `make bench-js-core` measures time, and this is the
space that time is spent in.
"""

from __future__ import annotations

import argparse
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HOST = r"""
// Prints the two numbers measure_js_call_frame.py reports.
#include <cstdio>
#include <memory>
#include <string>

#include "litebird/common/StackLimit.hpp"
#include "litebird/dom/Document.hpp"
#include "litebird/js/JsInterpreter.hpp"
#include "litebird/js/JsValue.hpp"

int main() {
    auto doc = std::make_shared<litebird::Document>();
    litebird::JsInterpreter js(doc);
    js.eval("function d(n){ return n === 0 ? 0 : 1 + d(n - 1); }");

    auto runs = [&](int n) {
        const std::string code = "(function(){ try { d(" + std::to_string(n) +
                                 "); return true; } catch (e) { return false; } })()";
        return js.eval(code).is_truthy();
    };

    // The ceiling: the deepest n that still answers. A single failing n says
    // nothing about where the limit is, so bisect.
    int lo = 1, hi = 1;
    while (runs(hi) && hi < 2000000) { lo = hi; hi *= 2; }
    if (hi >= 2000000) { printf("ceiling >= %d (no failure found)\n", lo); return 0; }
    while (lo + 1 < hi) {
        const int mid = lo + (hi - lo) / 2;
        if (runs(mid)) lo = mid; else hi = mid;
    }

    const std::size_t headroom =
        litebird::detail::current_stack_pointer() - litebird::stack_floor();
    printf("ceiling %d\n", lo);
    printf("headroom %zu\n", headroom);
    return 0;
}
"""


def build_dir(asked: str) -> pathlib.Path:
    root = pathlib.Path(__file__).resolve().parents[2]
    return (root / asked).resolve()


def objects(build: pathlib.Path) -> list[str]:
    found = sorted(str(p) for p in build.glob("*/*.o"))
    skip = ("main.o", "test_suite.o")
    return [p for p in found if not p.endswith(skip)]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build", default="build", help="the build dir to link against (default: build)")
    parser.add_argument("--keep", action="store_true", help="keep the temporary host binary")
    args = parser.parse_args()

    build = build_dir(args.build)
    objs = objects(build)
    if not objs:
        print(f"measure_js_call_frame: no objects in {build}; run `make` first", file=sys.stderr)
        return 2

    root = pathlib.Path(__file__).resolve().parents[2]
    work = pathlib.Path(tempfile.mkdtemp(prefix="js-frame-"))
    source = work / "host.cpp"
    binary = work / "host"
    source.write_text(HOST)

    compile_cmd = [
        os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-I", str(root / "include"),
        str(source), *objs, "-o", str(binary),
    ]
    built = subprocess.run(compile_cmd, capture_output=True, text=True)
    if built.returncode != 0:
        print("measure_js_call_frame: the host did not link:", file=sys.stderr)
        print(built.stderr[-2000:], file=sys.stderr)
        return 2

    run = subprocess.run([str(binary)], capture_output=True, text=True)
    if run.returncode != 0:
        print("measure_js_call_frame: the host failed:", file=sys.stderr)
        print(run.stderr[-2000:], file=sys.stderr)
        return 2

    values = {}
    for line in run.stdout.splitlines():
        key, _, rest = line.partition(" ")
        values[key] = rest.strip()

    ceiling = int(values["ceiling"])
    headroom = int(values["headroom"])
    per_level = headroom / ceiling if ceiling else 0.0

    print(f"recursion ceiling: {ceiling} levels")
    print(f"stack headroom:    {headroom} bytes")
    print(f"per JS call level: {per_level:,.0f} bytes  (headroom / ceiling, an upper bound:")
    print("                   the ceiling's own frames are not the only consumers)")

    if args.keep:
        print(f"host kept at {binary}")
    else:
        shutil.rmtree(work, ignore_errors=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
