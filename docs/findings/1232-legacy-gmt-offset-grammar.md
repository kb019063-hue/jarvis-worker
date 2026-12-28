# Finding 1232 — Legacy numeric GMT offsets ignored their grammar

**Severity:** browser-observable parse mismatch for legacy date strings.

The fallback Date parser discarded colons and accumulated an unbounded run of
offset digits. Inputs such as `GMT+12345`, `UTC+01000`, `GMT+999999` and
`GMT+01:00:00` therefore produced timestamps where Chromium 158 returns
`NaN`. The engine's handling of `UT` also did not mark it as an explicit UTC
zone before parsing a following offset.

Phase 1232 caps an unseparated offset at four digits, preserves measured
colon-separated hour/minute behavior (including the valid 100-hour
`GMT+0100:00` case), rejects the tested extra numeric field, and recognizes
`UT`. Its 115-line browser trial mended **61** answers with **0 lost**; all
**1,109** engine suites and **114** cross-origin checks pass. Whole test262
`built-ins language annexB` has **0 gained and 0 lost** tests.

This finding concerns implementation-defined legacy strings only. It makes no
claim that every non-ISO date spelling is standardized or fully matched.
