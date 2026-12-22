#!/usr/bin/env python3
"""CSS `font-variant-caps` against HarfBuzz: the same bytes, the same features.

What this asks is narrow and exact. One face (`tests/font/1349-caps.ttf`) is
shaped twice: by HarfBuzz, with the OpenType features CSS Fonts 4 §6.2 says a
value names, and by the engine's production `TrueTypeFont::shape_glyphs`
through the test-only probe. The two glyph arrays are compared field for field
-- glyph id, advances, offsets, cluster -- with no tolerance and no rounding.

The engine side is asked with the caps bits that value maps to, so what is
measured is the property's own table:

    normal            none
    small-caps        smcp
    all-small-caps    smcp, c2sc
    petite-caps       pcap
    all-petite-caps   pcap, c2pc
    unicase           unic
    titling-caps      titl

Exit codes: 0 every case agrees, 1 a disagreement, 2 a missing dependency,
font or failed probe. `--self-test` mutates one field of one expected array and
requires the comparator to notice, which is the check that this file can fail.

    python3 -m venv build/shaping-venv
    build/shaping-venv/bin/pip install -r tools/shaping/requirements.txt
    make verify-caps-features SHAPING_PYTHON=build/shaping-venv/bin/python
"""
import argparse
import hashlib
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_FONT = ROOT / "tests/font/1349-caps.ttf"

# The bits `TrueTypeFont::CapsFlags` gives each feature (FontRenderer.hpp).
CAPS_BITS = {
    "smcp": 1 << 0,
    "c2sc": 1 << 1,
    "pcap": 1 << 2,
    "c2pc": 1 << 3,
    "unic": 1 << 4,
    "titl": 1 << 5,
}

# (case, the CSS value, the features it names, the text)
CASES = [
    ("normal", "normal", [], "abfABcdCDeEFf"),
    ("small-caps", "small-caps", ["smcp"], "abfAB"),
    ("all-small-caps", "all-small-caps", ["smcp", "c2sc"], "abfAB"),
    ("petite-caps", "petite-caps", ["pcap"], "cdCD"),
    ("all-petite-caps", "all-petite-caps", ["pcap", "c2pc"], "cdCD"),
    ("unicase", "unicase", ["unic"], "eE"),
    ("titling-caps", "titling-caps", ["titl"], "Ff"),
    # A feature that names nothing in the run must change nothing, and the
    # letters each value does not name must come through untouched.
    ("small-caps-untouched", "small-caps", ["smcp"], "xyz"),
    ("titling-lowercase-untouched", "titling-caps", ["titl"], "abcdef"),
]


def caps_flags(features):
    bits = 0
    for feature in features:
        bits |= CAPS_BITS[feature]
    return bits


def compare(expected, actual):
    return expected == actual


def harness_expected(text, features):
    """HarfBuzz's answer: glyph, advances, offsets and cluster per glyph."""
    import uharfbuzz as hb

    data = DEFAULT_FONT.read_bytes()
    face = hb.Face(data)
    font = hb.Font(face)
    font.scale = (face.upem, face.upem)
    buffer = hb.Buffer()
    buffer.add_str(text)
    buffer.guess_segment_properties()
    hb.shape(font, buffer, {feature: True for feature in features})
    rows = []
    for info, position in zip(buffer.glyph_infos, buffer.glyph_positions):
        rows.append([info.codepoint, position.x_advance, position.y_advance,
                     position.x_offset, position.y_offset, info.cluster])
    return rows


def probe_actual(probe, text, bits):
    cps = [format(ord(ch), "x") for ch in text]
    command = [str(probe), str(DEFAULT_FONT), "ltr", "--caps=" + format(bits, "x")] + cps
    result = subprocess.run(command, capture_output=True, text=True, timeout=120)
    if result.returncode != 0:
        raise RuntimeError("probe failed (%s): %s" % (result.returncode, result.stderr.strip()))
    return json.loads(result.stdout)


def run(probe, output_path=None):
    if not DEFAULT_FONT.exists():
        print("missing fixture %s" % DEFAULT_FONT, file=sys.stderr)
        return 2
    data = DEFAULT_FONT.read_bytes()
    report = {
        "font": str(DEFAULT_FONT.relative_to(ROOT)),
        "font_sha256": hashlib.sha256(data).hexdigest(),
        "cases": {},
    }
    failures = 0
    for name, value, features, text in CASES:
        expected = harness_expected(text, features)
        actual = probe_actual(probe, text, caps_flags(features))
        agrees = compare(expected, actual)
        report["cases"][name] = {
            "value": value,
            "features": features,
            "text": text,
            "caps_flags": caps_flags(features),
            "expected": expected,
            "actual": actual,
            "agrees": agrees,
        }
        print("%-30s %-16s %-14s %s" % (
            name, value, "+".join(features) or "none",
            "agree" if agrees else "DIFFER"))
        if not agrees:
            failures += 1
            print("  expected %s" % expected)
            print("  actual   %s" % actual)
    report["failures"] = failures
    if output_path:
        Path(output_path).write_text(json.dumps(report, indent=2, sort_keys=True) + "\n")
    print("%d case(s), %d disagreement(s)" % (len(CASES), failures))
    return 0 if failures == 0 else 1


def self_test():
    """The comparator has to be able to fail, and on any field."""
    expected = [[278, 600, 0, 0, 0, 0], [35, 1000, 0, 0, 0, 1]]
    if not compare(expected, [[278, 600, 0, 0, 0, 0], [35, 1000, 0, 0, 0, 1]]):
        print("self-test: identical arrays did not compare equal", file=sys.stderr)
        return 1
    for index, field in [(0, 0), (0, 1), (1, 1), (1, 5)]:
        mutated = [list(row) for row in expected]
        mutated[index][field] += 1
        if compare(expected, mutated):
            print("self-test: a mutation at [%d][%d] went unnoticed" % (index, field), file=sys.stderr)
            return 1
    if compare(expected, expected[:-1]):
        print("self-test: a shorter array compared equal", file=sys.stderr)
        return 1
    if caps_flags(["smcp", "c2sc"]) != 0x3 or caps_flags(["titl"]) != 0x20:
        print("self-test: the caps bits are not the ones FontRenderer.hpp names", file=sys.stderr)
        return 1
    print("self-test: the comparator notices every field, a count and the bits")
    return 0


def main(argv):
    parser = argparse.ArgumentParser()
    parser.add_argument("--probe", default=str(ROOT / "build/shaping-probe"))
    parser.add_argument("--output")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)
    if args.self_test:
        return self_test()
    try:
        return run(Path(args.probe), args.output)
    except ImportError:
        print("uharfbuzz is not installed (tools/shaping/requirements.txt)", file=sys.stderr)
        return 2
    except (RuntimeError, subprocess.SubprocessError, json.JSONDecodeError) as error:
        print(str(error), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
