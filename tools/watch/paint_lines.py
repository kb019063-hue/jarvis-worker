#!/usr/bin/env python3
"""What a page is painted with, as lines a trial can hold against the reference browser.

    tools/watch/paint_lines.py BINARY PAGE.html PREFIX

prints `PREFIX painted "text" => rgb(r, g, b)` for every text that
`BINARY --dump-paint PAGE.html` draws: the colour of its first `DrawText`.
The page's script gives the browser the same question with the colour it
computes for that text's element:

    OUT('893 painted "' + el.textContent + '" => ' + getComputedStyle(el).color);

and `tools/watch/try.sh --paint 893 DIR/NAME` takes the engine's lines from
here and not from its own script, so that what is drawn is held against the
browser, and not what the engine tells of it. The two differ: on 8 December
2026 a host with a shadow tree was painted in its `:host` rule's colour and
told `getComputedStyle` the body's.

Each text of the page has to be there once (`x17x`, not `x`), and short
enough to be drawn in one piece.

    tools/watch/paint_lines.py --self-test
"""
import re
import subprocess
import sys

DRAW = re.compile(r'DrawText: \([-\d.]+, [-\d.]+\) "([^"]*)" Color: #([0-9a-fA-F]{2})([0-9a-fA-F]{2})([0-9a-fA-F]{2})')


def lines(dump, prefix):
    out, seen = [], set()
    for m in DRAW.finditer(dump):
        if m.group(1) in seen:
            continue
        seen.add(m.group(1))
        out.append('%s painted "%s" => rgb(%d, %d, %d)' % (prefix, m.group(1), int(m.group(2), 16), int(m.group(3), 16), int(m.group(4), 16)))
    return out


def self_test():
    dump = ('--- [Display List Paint Commands] ---\nTotal commands: 4\n  DrawCanvas: Color: #000000\n'
            '  DrawRect: [0, 0, 10, 10] Color: #070707\n  DrawText: (309.692, 0) "x1x" Color: #c80000\n'
            '  DrawText: (8.5, 20) "x2x" Color: #0066CC\n  DrawText: (9, 40) "x1x" Color: #000000\n')
    got = lines(dump, "7")
    checks = [
        ("a text's colour is read as the browser writes one", got[0] == '7 painted "x1x" => rgb(200, 0, 0)'),
        ("upper case in the dump is the same colour", got[1] == '7 painted "x2x" => rgb(0, 102, 204)'),
        ("a text drawn twice is told once, with its first colour", len(got) == 2),
        ("a rectangle is no text", not any("070707" in line or "7, 7, 7" in line for line in got)),
    ]
    for what, ok in checks:
        print("  [%s] %s" % ("ok  " if ok else "FAIL", what))
    bad = sum(1 for _, ok in checks if not ok)
    print("%d/%d pass" % (len(checks) - bad, len(checks)))
    return 1 if bad else 0


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--self-test":
        sys.exit(self_test())
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    dump = subprocess.run([sys.argv[1], "--dump-paint", sys.argv[2]], capture_output=True, text=True, errors="replace", timeout=120).stdout
    print("\n".join(lines(dump, sys.argv[3])))
