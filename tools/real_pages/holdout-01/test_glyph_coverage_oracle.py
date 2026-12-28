#!/usr/bin/env python3
"""Checks coordinate alignment, byte-exactness, and malformed masks."""
from glyph_coverage_oracle import compare, pixels

assert compare({}, {})['different'] == 0
assert compare(pixels(-1, 1, 2, 1, [0, 50]), pixels(0, 1, 1, 1, [50]))['different'] == 0
r = compare(pixels(0, 0, 2, 1, [50, 255]), pixels(0, 0, 2, 1, [49, 251]))
assert (r['ink'], r['different'], r['at_least_2'], r['at_least_4'], r['max_delta']) == (2, 2, 1, 1, 4)
for values in ([1], [0, 256], [-1, 0]):
    try:
        pixels(0, 0, 2, 1, values)
    except ValueError:
        continue
    raise AssertionError('invalid coverage accepted')
for args in ((0.5, 0, 1, 1, [1]), (0, True, 1, 1, [1]), (0, 0, 1.0, 1, [1]), (0, 0, 1, 1, [True])):
    try:
        pixels(*args)
    except ValueError:
        continue
    raise AssertionError('non-integer field accepted')
print('glyph coverage comparison controls pass')

# End-to-end exit statuses: 0 equal, 1 a true coverage difference, 2 invalid.
import json
import subprocess
import sys
import tempfile
from pathlib import Path
import freetype
from glyph_coverage_oracle import reference

here = Path(__file__).resolve().parent
font = here.parents[2] / 'tests/wpt/fonts/Ahem.ttf'
gid, ref = reference(freetype.Face(str(font)), ord('H'), 13)
assert ref
x = min(x for x, y in ref); y = min(y for x, y in ref)
w = max(x for x, y in ref) - x + 1; h = max(y for x, y in ref) - y + 1
entry = {'codepoint': 72, 'size': 13, 'glyph': gid, 'x': x, 'y': y,
         'width': w, 'height': h,
         'coverage': [ref.get((x+i, y+j), 0) for j in range(h) for i in range(w)]}
cases = [
    ('valid', {}, 0), ('fractional-origin', {'x': 0.5}, 2),
    ('fractional-codepoint', {'codepoint': 72.5}, 2),
    ('string-codepoint', {'codepoint': '72'}, 2),
    ('single-character-codepoint', {'codepoint': 'H'}, 2),
    ('boolean-codepoint', {'codepoint': True}, 2),
    ('negative-codepoint', {'codepoint': -1}, 2),
    ('outside-unicode', {'codepoint': 0x110000}, 2),
    ('surrogate', {'codepoint': 0xD800}, 2), ('null-codepoint', {'codepoint': None}, 2),
    ('fractional-size', {'size': 13.5}, 2), ('string-size', {'size': '13'}, 2),
    ('zero-size', {'size': 0}, 2), ('negative-size', {'size': -13}, 2),
    ('fractional-glyph', {'glyph': gid + 0.5}, 2),
    ('string-glyph', {'glyph': str(gid)}, 2), ('negative-glyph', {'glyph': -1}, 2),
    ('boolean-glyph', {'glyph': True}, 2),
    ('different-coverage', {'coverage': [0] * (w * h)}, 1),
]
with tempfile.TemporaryDirectory() as d:
    inp = Path(d) / 'input.json'
    def check(label, text, want):
        inp.write_text(text)
        proc = subprocess.run([sys.executable, str(here / 'glyph_coverage_oracle.py'),
                               str(font), str(inp)], capture_output=True, text=True)
        assert proc.returncode == want, (label, proc.returncode, proc.stdout, proc.stderr)
        assert 'Traceback' not in proc.stderr, (label, proc.stderr)
    for label, change, want in cases:
        check(label, json.dumps([{**entry, **change}]), want)
    for label, text in [('object', json.dumps(entry)), ('numeric-entry', '[1]'),
                        ('missing-codepoint', json.dumps([{k: v for k, v in entry.items() if k != 'codepoint'}])),
                        ('not-json', 'x'), ('empty-list', '[]')]:
        check(label, text, 2)
print('glyph coverage CLI exit-status controls pass')
