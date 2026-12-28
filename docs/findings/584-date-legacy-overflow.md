# Finding 584 — Legacy Date fields overflowed while reading digits

**Severity:** undefined behavior on untrusted date strings.

The legacy parser multiplied `int` minute, second and timezone-offset
accumulators by ten without checking overflow. For example, a UBSan-instrumented
baseline reports signed overflow on `Date.parse('Mar 5 2024 10:4294967296:00 GMT')`;
similar witnesses reach the seconds and GMT offset loops. A normal baseline
build returned a timestamp for this input, rather than safely rejecting it.

The parser now checks every accumulated digit before multiplication and
rejects values exceeding the signed-int maximum, preserving arbitrarily many
leading zeroes. This is an explicit policy for implementation-defined legacy
strings. It is not a claim that Node agrees on all malformed strings: Node
accepts some overlong seconds.

`python3 tools/conformance/verify_date_legacy_overflow.py` reports **30/78 →
78/78** engine-policy checks; Node agrees with all **8/8** ordinary controls.
Targeted UBSan reproduces three baseline overflows and reports none on the
fixed witnesses or oracle. Pinned test262 Date remains **598/610** with no
regression. Other parser paths are outside this finding.
