# Finding 569 — Date accepted invalid timezone offset components

**Severity:** incorrect parsing of otherwise recognized date-time strings.

`Date.parse('2024-03-05T12:34:56.789+00:60')` returned the timestamp for
one hour east of UTC instead of NaN. The ISO-like parser read two digits for
each timezone component but validated neither range. An invalid offset was
therefore normalized by arithmetic, despite offset hours having range 00–23
and minutes 00–59 in the ECMAScript date-time string format.

The parser now remembers an invalid range and, once it recognizes the complete
form and the existing date/time component checks pass, returns a recognized
NaN, preventing legacy fallback. Existing colonless offsets are checked too as
an implementation extension. This change does not address other malformed
forms, fallbacks, or general date parsing differences.

`python3 tools/conformance/verify_date_offset_ranges.py` checks both entry
points against independent timestamp arithmetic and Node: **256/784** before,
**784/784** after. The fixed suite `tests/suites/569-date-offset-ranges.cpp`
covers the same boundaries under `make test`. Pinned test262 Date remains
**598/610**, with no gains or losses.
