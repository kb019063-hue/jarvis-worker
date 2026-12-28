# Phase 1332 — A very large negative month keeps its balanced year

Finding 1332. Phase 594 made month normalization safe for huge values: the
normalized year is checked before any cast, the remainder comes from `fmod`,
and inside the signed 64-bit range `make_time` divides in integers. It left
one limitation on the record, in its phase and its finding alike: for very
large negative months the remaining path divides in binary64, division can
round before the floor, and the oracle therefore excluded the negative
exponents from 56 up. The comment in `make_time` called that path
approximate. This phase measures it. **The limitation is empty:** no engine
change was needed, and the comment now says why the path is exact.

## What was wrong

Only the record. The oracle `tools/conformance/verify_date_month_overflow.py`
skipped every cancelling case with a negative month of 2^56 or more, so the
range `|month| >= 2^63` — the range `make_time` serves by
`std::floor(month / 12.0)` — was held to nothing on either sign, and the
negative side of the smaller exponents was excluded on the same suspicion.

## The measurement

A cancelling case names its year from the exact integer quotient, so the
balanced year is zero whatever the month: `Date.UTC(-float(month // 12),
month, 1)` must answer the first of that month in year zero, by integer
calendar arithmetic. Node answers `NaN` for every such case (its year
argument is out of its range before the cancellation can happen), so — as
Phase 594 established — the oracle is the integer arithmetic, and Node is
held only to the ordinary controls.

- The extended oracle (below) asks both signs at every exponent from 53 to
  70 and sampled cancelling months at 63, 80, 100 and 119 bits: **196/196**
  readings agree with integer arithmetic on this tree, and **196/196** on a
  binary built from `main` at `1c5fed9` — the same answers before and after,
  because nothing in the engine moved. Node agrees with **28/28** ordinary
  and non-cancelling controls, as before.
- Before the oracle was extended, a sampled probe on the `main` binary
  (seed 7, 1,368 cancelling months from 63 to 119 bits, both signs, asked
  through `Date.UTC` and through `setUTCFullYear`) read **0 disagreements
  in 2,736 readings**. The probe is not kept as a tool; the oracle's fixed
  seed carries the same shape of evidence inside the repository.

Why the division path is exact there, in one paragraph: after the
truncation at the top of `make_time` the month is an integer-valued double,
and at `|month| >= 2^63` such a double is a multiple of a spacing of 2048
or more. Its exact quotient by 12 therefore sits less than 1 below the
integer the division rounds to, while the quotient's own spacing is 128 or
more — the fractional part is swallowed, and `floor` of the rounded
quotient is the correctly rounded exact quotient. The one case that could
still separate the paths is the halfway tie, and it would need the month to
be 12 times a half-spacing point plus a remainder under 12, which is never
a multiple of the month's spacing. The int64 path and the division path are
the same function on the values each receives.

## What changed

- `src/js/BuiltinsDate.cpp`: the comment in `make_time` no longer calls the
  large-month path approximate; it carries the measurement above. No code
  changed: the arithmetic is byte-identical in effect to `main`'s.
- `tools/conformance/verify_date_month_overflow.py`: the exclusion is gone.
  Powers run 53 to 70 on both signs, and a fixed-seed sample of cancelling
  months at 63, 80, 100 and 119 bits joins them, inverted from the exact
  double the literal rounds to.
- `tests/suites/1332-a-very-large-negative-month-keeps-its-balanced-year.cpp`:
  62 cancelling cases (both signs, exponents 56 to 70, sampled widths, the
  neighbourhood of -2^63), each asked through both doors: **124 readings**.
  It passes on `main`'s binary too, which is the point recorded in finding
  1332: the suite guards the boundary Phase 594 could not check, against a
  future change to either path.

## Verification

- `python3 tools/conformance/verify_date_month_overflow.py --binary build/litebird`:
  **196/196** month normalization checks agree with integer arithmetic; Node
  agrees with **28/28** ordinary and non-cancelling controls. The same
  command against a binary built from `main` at `1c5fed9` prints the same
  two numbers.
- `make -j2 suite SUITE=tests/suites/1332-a-very-large-negative-month-keeps-its-balanced-year.cpp`:
  the suite passes alone (124 readings over 62 cases), and alone in the
  sanitizer build by `make asan-suite SUITE=tests/suites/1332-a-very-large-negative-month-keeps-its-balanced-year.cpp`
  (the first attempt at `-j2` was OOM-killed in this sandbox with two
  sanitizer compiles side by side; serial, it passes).
- `make -j1 fuzz`: every part clean (parser, media 2,400 cases, colour, brotli,
  network 57 curated + 150 mutations, 0 findings).
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=<main binary> --binary after=build/litebird built-ins/Date`:
  **602/610** on both, 0 gained and 0 lost.
- `make -j2 test`: **1170/1170** engine suites and **114/114** cross-origin
  checks passed.
- `make -j2 conformance`: **1973/1973**. `make -j2 js-conformance`:
  **1201/1203**, everyday probes **90/90**. `make -j2 dom-conformance`:
  **678/678**, everyday **68/68**. `make -j2 url-conformance`: **1188/1188**.
  `make -j2 xml-conformance`: **1718/1718**. `make -j2 wpt`:
  **10123/10384**, 261 listed, **0 unlisted**. `make -j2 diff-trees`: 6,000
  random pages and fragments equal to corrected parse5, 0 differ.
  `make -j2 diff-xml`: 4,000 documents, **0 differ**; round trip **3000/3000**.

## Still open

The row's other remainder, untouched here: the existing +-400,000 year
guard in `make_time` is not the exact finite-time-value boundary MakeDay
names, and Phase 594 recorded why removing it on the year/day cancellation
hypothesis would have been wrong. The guard, other date arithmetic and the
timezone paths are as `main` left them.
