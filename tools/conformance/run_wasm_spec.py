#!/usr/bin/env python3
"""Runs the WebAssembly specification's own test scripts against Litebird.

Every module, call and expected error of tests/wasm-spec/core.json.gz -- and of
the proposal suites beside it, tail-call.json.gz and multi-memory.json.gz -- goes
through the JavaScript interface a page uses (tools/conformance/wasm_spec_run.js).
See tests/wasm-spec/README.md. `--engine node` runs the same text under Node.
"""

import argparse
import gzip
import json
import os
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def run(engine, script, commands, timeout):
    """(passed, failures), with one failure when the engine gave no result."""
    with tempfile.TemporaryDirectory() as folder:
        source = os.path.join(folder, "case.js")
        with open(source, "w", encoding="utf-8") as out:
            out.write("const COMMANDS = %s;\n%s" % (json.dumps(commands), script))
        if os.path.basename(engine) == "node":
            command = [engine, source]
        else:
            page = os.path.join(folder, "case.html")
            with open(page, "w", encoding="utf-8") as out:
                out.write("<!DOCTYPE html><title>wasm</title>")
            command = [engine, "--run-script", source, page]
        try:
            done = subprocess.run(command, capture_output=True, timeout=timeout)
        except subprocess.TimeoutExpired:
            return 0, [[0, "harness", "no result after %d s" % timeout]]
    text = done.stdout.decode("utf-8", "replace")
    for line in text.splitlines():
        at = line.find("WASM-SPEC {")
        if at >= 0:
            result = json.JSONDecoder().raw_decode(line[at + len("WASM-SPEC "):])[0]
            return result["passed"], result["failures"]
    tail = (text + done.stderr.decode("utf-8", "replace")).strip()[-300:]
    return 0, [[0, "harness", "no result, exit %d: %s" % (done.returncode, tail)]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--engine", default=os.path.join(ROOT, "build", "litebird"))
    parser.add_argument("--filter", default="", help="only scripts with this in their name")
    parser.add_argument("--timeout", type=int, default=120, help="seconds for one script")
    parser.add_argument("--show", type=int, default=20, help="how many failures to print")
    parser.add_argument("--suites", default="core.json.gz,tail-call.json.gz,multi-memory.json.gz",
                        help="comma-separated files in tests/wasm-spec to run")
    args = parser.parse_args()

    scripts = {}
    for name in args.suites.split(","):
        if not name:
            continue
        with gzip.open(os.path.join(ROOT, "tests", "wasm-spec", name), "rt", encoding="utf-8") as data:
            loaded = json.load(data)
        overlap = set(scripts) & set(loaded)
        if overlap:
            raise SystemExit("duplicate script name(s) in %s: %s" % (name, ", ".join(sorted(overlap))))
        scripts.update(loaded)
    with open(os.path.join(ROOT, "tools", "conformance", "wasm_spec_run.js"), encoding="utf-8") as source:
        harness = source.read()
    with open(os.path.join(ROOT, "tests", "wasm-spec", "expected-failures.txt"), encoding="utf-8") as listed:
        expected = {line.split()[0] for line in listed if line.strip() and line[0] != "#"}
    scripts = {name: commands for name, commands in scripts.items() if args.filter in name}
    if not scripts:
        print("no script matches", args.filter)
        return 1

    passed = total = 0
    failures = []
    for name, commands in scripts.items():
        good, bad = run(args.engine, harness, commands, args.timeout)
        passed += good
        total += len(commands)
        failures += [(name, *failure) for failure in bad]
    failed = {"%s:%d" % failure[:2] for failure in failures}
    fixed = sorted(line for line in expected - failed if line.split(":")[0] in scripts)
    failures = [failure for failure in failures if "%s:%d" % failure[:2] not in expected]
    for name, line, kind, why in failures[:args.show]:
        print("%s:%d: %s: %s" % (name, line, kind, why))
    if len(failures) > args.show:
        print("... and %d more" % (len(failures) - args.show))
    for line in fixed:
        print("%s passes now: take it out of expected-failures.txt" % line)
    print("WebAssembly specification: %d/%d commands pass in %d scripts; %d fail and are not listed"
          % (passed, total, len(scripts), len(failures)))
    return 1 if failures or fixed else 0


if __name__ == "__main__":
    sys.exit(main())
