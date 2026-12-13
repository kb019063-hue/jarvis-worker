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
