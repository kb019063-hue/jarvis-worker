# Phase 574 — Date end-of-day keeps every fractional digit

Finding 574. The ISO-like parser allows `24` hours only when the other time
components are zero. It discarded fractional digits after milliseconds
before that check, however, so `2024-02-29T24:00:00.0001Z` was accepted as
midnight. It also returned `false` for `24:01`, inviting the legacy parser to
accept the otherwise recognized date-time.

The parser now records whether **any** fractional digit is nonzero, including
digits after the third. For an otherwise recognized date-time with hour 24,
nonzero minutes, seconds or fraction yield a recognized NaN, preventing
legacy fallback. Ordinary hours retain the existing millisecond truncation;
zero-valued `24:00` advances to the next day. Fractions with more than three
digits are an existing engine/Node extension, not the exact ECMAScript date
format, and are explicitly included as compatibility coverage.

## Verification

- `python3 tools/conformance/verify_date_end_of_day.py --binary build/litebird-before-574`:
  **1,188/1,728** checks agree with arithmetic and Node on the baseline.
- `python3 tools/conformance/verify_date_end_of_day.py`: **1,728/1,728** in
  UTC, America/New_York and Asia/Kolkata. Cases cover both entry points,
  two date boundaries, hours 00/23/24, component and fractional boundaries,
  and positive, negative and UTC offsets. The expectations use independent
  timestamp arithmetic; Node agrees with each.
- `make -j2 test`: **605/605** engine suites and **114/114** cross-origin
  checks passed. `tests/suites/574-date-end-of-day.cpp` adds the same matrix
  and local-time controls.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=build/litebird-before-574 --binary after=build/litebird built-ins/Date`:
  pinned test262 **598/610 → 598/610**, no gained or lost tests.
- `python3 tools/conformance/verify_date_offset_ranges.py`: **784/784**.
- `make js-conformance`: **1,154/1,158** corpus cases and **90/90** everyday probes.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py`: passed.

Other ISO validation, implementation-defined legacy parsing, realms and
Temporal remain outside this change. Recognition and existing bounds for
components other than the 24-hour rule have not been rewritten.
