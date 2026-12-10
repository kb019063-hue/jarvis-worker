# A page's cost is measured beside Chromium

**A page's cost is measured beside Chromium** since Phase 1030
([phase](../phases/1030-a-page-s-cost-is-measured-beside-chromium.md),
[finding](../findings/1030-a-page-that-animates-spends-the-wall-limit.md)):
`make bench-pages` (`tools/bench/bench_pages.py`) opens six of the real pages
`tools/real_pages/` freezes — the PEP 8 article, `git-add.html`, Mothereff's
byte counter and Punycode editor, 2048 and Hextris — and times a fresh engine
process from the first byte of the file to a painted 800×600 PNG. The same six
bytes are served to Chromium 158 from a loopback server, timed cold (a fresh
browser process per run, as the engine is) and warm (one browser, a fresh page
per run, for context only). Medians of three interleaved runs on the tree of
`a65a8f5f`:

| page | HTML | engine | Chromium cold | ratio | Chromium warm |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `pep-0008` | 121,592 B | 274.4 ms | 602.9 ms | 0.46× | 215.0 ms |
| `git-add` | 54,503 B | 148.7 ms | 329.3 ms | 0.45× | 148.0 ms |
| `byte-counter` | 1,202 B | 70.2 ms | 483.1 ms | 0.15× | 152.0 ms |
| `2048` | 3,988 B | 45.8 ms | 433.2 ms | 0.11× | 168.7 ms |
| `hextris` | 11,710 B | 10,303.3 ms | — | stopped | — |
| `punycode` | 992 B | 73.4 ms | 377.0 ms | 0.19× | 139.7 ms |

The engine's own floor — a one-paragraph page through the same command — is
**26.6 ms**, so most of a small page's number is the process, not the page.
Chromium's warm median over the five static pages is **152.0 ms**; the
difference between a page's cold and warm numbers is the browser's start-up,
not the page's work. The ratios are **not** a claim that the frames agree:
`tools/real_pages/` records 0 exact matches in 19 comparable frames, and this
target times painting, it does not grade pixels.

**Still open:** a page whose timers never go quiet cannot be timed this way —
Hextris runs to the engine's own 10 s wall limit, and the benchmark now prints
`stopped` and withholds its ratio rather than call the limit a page load. The
CLI has no "paint the first frame and return" mode. A per-stage split (parse,
style, layout, paint, PNG) would say which fifth of a page's milliseconds is
which; today the tool reports the whole and the floor. There is no CI gate:
`BENCH_PAGES_MAX_RATIO` exists and `make bench-pages` leaves it empty. When it
is set the gate fails closed — a missing Chromium sample, a page the wall limit
stopped, no reference at all, or `--runs 0` is a failure, not a pass — and an ungated run
that lost samples still reports `chromium_failed_samples` and prints a `*`. Six
pages from five publishers are a diagnostic sample, not an estimate of the
web; more pages, and a fresh capture of the same five sources, are open. The
JavaScript lane is still `make bench-js-core`'s: this phase did not change it,
and its ratio includes both process starts (Node's is ~23 ms against the
engine's ~4 ms there), so it is a floor, not a measurement of the evaluator.

## Files

`tools/bench/bench_pages.py`, `tools/bench/page_time.cjs`, `Makefile`,
`README.md`, `AGENTS.md`

## Described in

`docs/phases/1030-a-page-s-cost-is-measured-beside-chromium.md`,
`docs/findings/1030-a-page-that-animates-spends-the-wall-limit.md`

## Note

`python3 tools/bench/bench_pages.py build/litebird --runs 3` is the run above;
`--self-test` checks the arithmetic, the page-name-to-file mapping and the
arguments without an engine. The pages are captured into `build/real-pages`
from `codeload.github.com` on first use by `tools/real_pages/capture.py`, and
Chromium is installed into `build/reference` by
`tools/reference/diff_reference.py`; both are untracked. Nothing is fetched
from the network while a page is timed: the engine reads the tree through
`--map-origin`, Chromium through `127.0.0.1`, and both read the same bytes.
