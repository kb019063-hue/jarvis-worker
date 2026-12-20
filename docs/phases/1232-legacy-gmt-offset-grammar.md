# Phase 1232 — Legacy GMT numeric offsets follow Chromium's measured grammar

Finding 1232. `parse_legacy` consumed every digit and colon after a `GMT` or
`UTC` token, then flattened the digits into an `HHMM` value. This accepted
long unseparated offsets that Chromium 158 rejects and made colon placement
change the value silently. The parser also failed to mark `UT` as an explicit
UTC designator.

The unseparated numeric offset is now limited to four digits, including
leading zeroes. A colon keeps the hour and minute fields distinct; a minute
field contributes only when it is one or two digits with value 0–59. The
measured legacy quirks remain: `GMT+0100:00` means 100 hours, `GMT+01:000`
means one hour, `GMT+01:` and `GMT+01::00` mean one hour, while
`GMT+01:00:` and `GMT+01:00:00` are invalid. `GMT`, `UTC` and `UT` all take
the same numeric-offset path. Phase 584's contradictory long-offset controls
were updated, and its minute/second overflow coverage remains intact.

## Verification

- `WATCH_STATE=/tmp/watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/canvas/1232-legacy-gmt-offset-grammar`: **115 lines**, main differed from Chromium on **61**, the changed engine on **0** — **61 mended, 0 lost**.
- `TZ=UTC make -j2 test`: **1,109/1,109** engine suites and **114/114** cross-origin checks, including Phases 584 and 1232.
- `python3 tools/conformance/verify_date_legacy_overflow.py --binary build/litebird`: **78/78** policy answers; Node agrees with **8/8** ordinary controls.
- `TZ=UTC python3 tools/conformance/run_test262.py --jobs 2 --binary before=/tmp/watch/pm/litebird --binary after=build/litebird built-ins language annexB`: **39,185/47,967** passed before and after; **0 gained, 0 lost**.
- `make conformance`: **1,973/1,973** tree-construction cases. `make js-conformance`: **1,154/1,158** corpus cases, **90/90** everyday probes, including **21/21** date cases. `make dom-conformance`: **678/678**; `make url-conformance`: **1,188/1,188**; `make xml-conformance`: **1,718/1,718**.
- `make wpt`: **9,570/9,824** subtests; the **254** failures were in the repository's listed categories. `make diff-trees`: four 1,500-page runs, **0** differences against corrected parse5 results. `PATH=/tmp/1232-venv/bin:$PATH make diff-xml`: **3,958/4,000** agree with both XML references, **0** differential failures; **3,000/3,000** round trips.
- `make -j2 asan-suite SUITE=tests/suites/1232-legacy-gmt-offset-grammar.cpp`: **1** suite passed under ASan/UBSan. `make asan-fuzz`: **0 findings** across the sanitizer fuzz parts.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: passed.

Other implementation-defined legacy date spellings are outside this phase.
