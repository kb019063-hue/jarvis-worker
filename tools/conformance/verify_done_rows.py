#!/usr/bin/env python3
"""Whether the rows of "Open tasks" that this phase verified are still done.

Each case below is one row's claim, as one question asked of the engine, and
the answer Node v22.22.3 gives it. The engine must give the same one: a row
whose claim the engine answers with Node's answer is a row that has been
mended, whatever its row in `AGENTS.md` still says.

    python3 tools/conformance/verify_done_rows.py                 # build/litebird
    python3 tools/conformance/verify_done_rows.py --binary /tmp/x
    python3 tools/conformance/verify_done_rows.py --node          # ask Node too

`--node` needs a `node` on PATH; the engine is the one that is graded. The
answers are pinned here rather than read from Node at run time, so this is a
floor CI can hold without a second engine: `--node` is for the day a case is
added, to see that the pinned answer is still the browser's.

The number in front of each case is the row's place in the table **when the
phase that added it measured the row**. The landing session moves a finished
row out of the table, so the places of the rows after it move up: a number
here is a record of where the row was, not a lookup into today's table.
"""

from __future__ import annotations

import argparse
import json
import os
import shutil
import subprocess
import sys

# (row of AGENTS.md, id, the question, Node v22.22.3's answer, struck in 1201)
CASES = [
    (72, "array-destructuring",
     "var saved = Array.prototype[1]; Array.prototype[1] = 'P';"
     " try { var a = [1, , 3]; var [x, y] = a; return x + ',' + y; }"
     " finally { if (saved === undefined) { delete Array.prototype[1]; } else { Array.prototype[1] = saved; } }",
     "1,P", True),
    (90, "json-reviver-source",
     "return JSON.parse('{\"a\":1}', function (k, v, ctx) { return k === 'a' ? (ctx ? ctx.source : 'noctx') : v; }).a;",
     "1", True),
    (92, "date-tojson-generic",
     "return Date.prototype.toJSON.call({ toISOString: function () { return 'x'; } });", "x", True),
    (92, "date-tojson-primitive",
     "try { Date.prototype.toJSON.call({}); return 'no throw'; } catch (e) { return 'THROW ' + e.name; }",
     "THROW TypeError", True),
    (94, "date-constructor-order",
     "var log = [];"
     " var d = new Date({ valueOf: function () { log.push('y'); return 2021; } },"
     "                 { valueOf: function () { log.push('m'); return 0; } },"
     "                 { valueOf: function () { log.push('d'); return 1; } });"
     " return log.join('') + ' ' + d.getFullYear();", "ymd 2021", True),
    (96, "invalid-date-converts-first",
     "var d = new Date(NaN), log = [];"
     " d.setHours({ valueOf: function () { log.push('h'); return 1; } });"
     " return log.join('') + ' ' + String(d.getTime());", "h NaN", True),
    (98, "noncallable-to-primitive",
     "var o = {}; o[Symbol.toPrimitive] = 1;"
     " try { return o + ''; } catch (e) { return 'THROW ' + e.name; }", "THROW TypeError", True),
    (102, "symbol-wrapper-to-primitive",
     "try { return String(Object(Symbol('x'))); } catch (e) { return 'THROW ' + e.name; }",
     "THROW TypeError", True),
    (104, "date-to-primitive",
     "return typeof Date.prototype[Symbol.toPrimitive];", "function", True),
    (106, "date-minus-zero-year",
     "return String(Date.parse('-000000-01-01T00:00:00Z'));", "NaN", True),
    (108, "date-display-year",
     "var d = new Date(Date.UTC(-1, 0, 1));"
     " return d.toUTCString() + ' | ' + d.toDateString();",
     "Fri, 01 Jan -0001 00:00:00 GMT | Fri Jan 01 -0001", True),
    (112, "legacy-set-year",
     "return typeof Date.prototype.setYear + ' ' + new Date(0).setYear(95);",
     "function 788918400000", True),
    (117, "date-offset-range",
     "return String(Date.parse('2020-01-01T00:00:00+24:00'));", "NaN", True),
    (119, "date-end-of-day-digits",
     "return String(Date.parse('2020-01-01T24:00:00.0001Z'));", "NaN", True),
    (131, "subclass-default-constructor",
     "var saved = Array.prototype[Symbol.iterator];"
     " Array.prototype[Symbol.iterator] = function () { throw new Error('iterated'); };"
     " try { var a = new (class extends Array {})(1, 2); return a.length + ' ' + a[1]; }"
     " finally { Array.prototype[Symbol.iterator] = saved; }", "2 2", True),
    (187, "init-event-keeps-its-event",
     "var e = new MessageEvent('m', { data: 1, bubbles: true });"
     " try { e.initMessageEvent('x', false, false, 2, 'o', 'l', null, [1]); return 'no throw'; }"
     " catch (err) { return [err.name, e.type, e.bubbles, e.cancelable, e.data, e.origin,"
     "                          e.lastEventId].join('|'); }", "TypeError|m|true|false|1||", True),
    (189, "message-event-ports-frozen",
     "return Object.isFrozen(new MessageEvent('m', { ports: [] }).ports);", "true", False),
    # Phase 1225 found these still open and still answered.
    (45, "symbol-key-from-an-object",
     "var o = {}; var s = Symbol('k');"
     " o[{ toString: function () { return s; } }] = 1;"
     " return Object.getOwnPropertySymbols(o).length + ' ' + o[s];", "1 1", True),
    (60, "values-told-a-key-is-still-there",
     "var o = { get a() { delete o.b; return 1; }, b: 2 };"
     " return JSON.stringify(Object.values(o)) + ' ' + JSON.stringify(Object.entries(o));",
     '[1] [["a",1]]', True),
    (61, "error-without-a-message-owns-none",
     "return Object.prototype.hasOwnProperty.call(new Error(), 'message') + ' '"
     " + Object.prototype.hasOwnProperty.call(new Error('x'), 'message') + ' '"
     " + JSON.stringify(Object.keys(new Error()));", "false true []", True),
    (62, "duplicate-lexical-is-a-syntax-error",
     "try { eval('let q; let q;'); return 'no throw'; } catch (e) { return 'THROW ' + e.name; }",
     "THROW SyntaxError", True),
    (63, "delete-super-property-is-a-reference-error",
     "class A {} class B extends A { m() { delete super.x; } }"
     " try { new B().m(); return 'no throw'; } catch (e) { return 'THROW ' + e.name; }",
     "THROW ReferenceError", True),
]

def script() -> str:
    """One `--run-js` program: every case, its answer printed as `id<TAB>answer`."""
    lines = []
    for _row, cid, question, _expected, _struck in CASES:
        body = question.strip()
        lines.append(f"(function () {{ var v; try {{ v = String((function () {{ {body} }})()); }}"
                     f" catch (e) {{ v = 'THROW ' + e.name; }}"
                     f" console.log({json.dumps(cid + chr(9))} + v); }})();")
    return "\n".join(lines) + "\n"


def run(binary: str) -> dict[str, str]:
    proc = subprocess.run([binary, "--run-js", script()], capture_output=True, text=True, timeout=120)
    answers = {}
    for line in proc.stdout.split("\n"):
        if "\t" in line:
            key, value = line.split("\t", 1)
            answers[key] = value
    if not answers:
        sys.stderr.write(proc.stdout + proc.stderr)
    return answers


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--binary", default="build/litebird")
    parser.add_argument("--node", action="store_true", help="ask Node v22.22.3 the same questions too")
    args = parser.parse_args()

    answers = run(args.binary)
    by_id = {cid: (row, question, expected, struck) for row, cid, question, expected, struck in CASES}
    wrong = []
    for cid, (row, _question, expected, struck) in by_id.items():
        got = answers.get(cid)
        mark = "ok  " if got == expected else "FAIL"
        if got != expected:
            wrong.append((row, cid, expected, got))
        print(f"  {mark}  row {row:3d}  {cid:28s} {got!r}" + ("" if struck else "   (verified, not struck)"))

    if args.node:
        node = shutil.which("node")
        if not node:
            print("  note  no node on PATH")
        else:
            theirs = run_node(node)
            for cid, (row, _question, expected, _struck) in by_id.items():
                agree = theirs.get(cid) == expected
                print(f"  {'ok  ' if agree else 'FLAT'}  node row {row:3d} {cid:28s} {theirs.get(cid)!r}")

    struck = len({row for row, _q, _e, s in by_id.values() if s})
    rows = len({row for row, _q, _e, _s in by_id.values()})
    print(f"\nverify_done_rows: {len(by_id)} case(s) for {rows} row(s), {struck} struck, "
          f"{len(wrong)} failure(s)")
    return 1 if wrong else 0


def run_node(node: str) -> dict[str, str]:
    program = "\n".join(
        f"(function () {{ var v; try {{ v = String((function () {{ {q} }})()); }}"
        f" catch (e) {{ v = 'THROW ' + e.name; }}"
        f" console.log({json.dumps(cid + chr(9))} + v); }})();"
        for _row, cid, q, _expected, _struck in CASES)
    proc = subprocess.run([node, "-e", program], capture_output=True, text=True, timeout=120)
    answers = {}
    for line in proc.stdout.split("\n"):
        if "\t" in line:
            key, value = line.split("\t", 1)
            answers[key] = value
    return answers


if __name__ == "__main__":
    sys.exit(main())
