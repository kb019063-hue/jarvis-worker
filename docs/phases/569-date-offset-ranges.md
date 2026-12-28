# Phase 569 — Date numeric timezone offsets have bounded components

Finding 569. `Date.parse` and the one-argument Date constructor accepted
otherwise recognized date-time strings with numeric UTC offsets such as
`2024-03-05T12:34:56.789+24:00` and `+00:60`, and treated them as arithmetic
minutes. The date-time string format limits offset hours to 00–23 and offset
minutes to 00–59.

The ISO-like parser now records an invalid offset while reading the existing
syntax. Once the entire input has been recognized and other existing checks
pass, it returns a recognized NaN instead of falling through to legacy
parsing. Valid offsets, their signs, date-only and offset-free local date-times
are unchanged. The existing no-colon offset extension is also range-checked;
it is an engine compatibility extension, not the standard format.

## Verification

- `python3 tools/conformance/verify_date_offset_ranges.py --binary build/litebird-before-569`:
  **256/784** checks agreed with arithmetic and Node on the baseline.
- `python3 tools/conformance/verify_date_offset_ranges.py`: **784/784** in
  UTC, America/New_York and Asia/Kolkata. Both `Date.parse` and the
  constructor are checked across two dates, both signs, valid and invalid
  components, and colon/no-colon forms. Node agrees on every case; the
  independently calculated expected timestamps do not rely on Node.
- `make -j2 test`: **596/596** engine suites and **114/114** cross-origin
  checks passed, including `tests/suites/569-date-offset-ranges.cpp`.
- `make js-conformance`: **1,154/1,158** corpus cases and **90/90** everyday probes.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=build/litebird-before-569 --binary after=build/litebird built-ins/Date`:
  pinned test262 **598/610 → 598/610**, no gained or lost tests.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py`: passed.

Other ISO validation and implementation-defined legacy date parsing are not
addressed; the range check applies to otherwise recognized forms, not a
complete strict-ISO parser rewrite. Realms and Temporal remain separate.
