#!/usr/bin/env python3
"""Replay the read-only worker diagnostic; it is separate from the frozen gates."""

import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile


HERE = Path(__file__).resolve().parent
FROZEN = HERE.parent / "holdout-02"
COMMANDS = (
    ("read", "typeof Worker"),
    ("click", "#number1"),
    ("read", "document.activeElement.id"),
    ("type", "6"),
    ("key", "Tab"),
    ("read", "document.activeElement.id"),
    ("read", "document.querySelector('#number1').value"),
    ("click", "#number2"),
    ("read", "document.activeElement.id"),
    ("type", "7"),
    ("key", "Tab"),
    ("read", "document.activeElement.id"),
    ("read", "document.querySelector('#number2').value"),
    ("read", "document.querySelector('.result').textContent"),
)


def normalized(text):
    # Match the committed diagnostic: raw empty READ values are written as
    # <empty> so git diff --check does not reject trailing whitespace.
    return "\n".join("READ\t<empty>" if line == "READ\t" else line for line in text.splitlines()) + "\n"


def run(capture, driver, prefix):
    manifest = json.loads((FROZEN / "manifest.json").read_text())
    page = next(page for page in manifest["pages"] if page["id"] == "H2")
    site = capture.resolve() / "H2"
    if (site / ".revision").read_text() != page["sha"]:
        raise ValueError(f"{site}: revision differs from the frozen manifest")
    prefix = prefix.resolve()
    prefix.parent.mkdir(parents=True, exist_ok=True)
    commands = "".join(f"{op}\t{arg}\n" for op, arg in COMMANDS)
    return subprocess.run([str(driver.resolve()), str(site), page["path"], str(prefix)], input=commands,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                          timeout=manifest["native_wall_seconds"], check=False)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("capture", type=Path, help="holdout-02 capture root containing H2/.revision")
    parser.add_argument("driver", type=Path, help="compiled frozen native driver")
    parser.add_argument("--output", type=Path, help="write the normalized trace here instead of stdout")
    parser.add_argument("--shots", type=Path, help="prefix for before/after PNGs; defaults to a temporary directory")
    args = parser.parse_args(argv)
    try:
        if args.shots:
            process = run(args.capture, args.driver, args.shots)
        else:
            with tempfile.TemporaryDirectory() as temporary:
                process = run(args.capture, args.driver, Path(temporary) / "worker-")
    except (OSError, ValueError, subprocess.TimeoutExpired) as error:
        print(error, file=sys.stderr)
        return 1
    output = normalized(process.stdout)
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(output)
    else:
        sys.stdout.write(output)
    if process.returncode == 0 and output.splitlines().count("END") != 1:
        print("native diagnostic did not finish with END", file=sys.stderr)
        return 1
    return process.returncode


if __name__ == "__main__":
    sys.exit(main())
