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
per run, for context only). Medians of three interleaved runs on
the tree of Phase 1049, which is also where Hextris stopped being a page the
engine could not time at all: the settle budget now ends a page that animates
at the frame it reached instead of at the 10 s wall limit
([phase](../phases/1049-a-page-that-animates-is-painted-at-its-first-frame.md),
[finding](../findings/1049-the-settle-budget-was-spent-only-by-waiting.md)).

| page | HTML | engine | Chromium cold | ratio | Chromium warm |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `pep-0008` | 121,592 B | 272.7 ms | 587.4 ms | 0.46× | 182.1 ms |
| `git-add` | 54,503 B | 143.1 ms | 320.6 ms | 0.45× | 150.2 ms |
| `byte-counter` | 1,202 B | 67.3 ms | 470.3 ms | 0.14× | 147.6 ms |
| `2048` | 3,988 B | 44.2 ms | 403.4 ms | 0.11× | 171.4 ms |
| `hextris` | 11,710 B | 349.8 ms | 1,257.0 ms | 0.28× | 710.5 ms |
| `punycode` | 992 B | 68.6 ms | 378.9 ms | 0.18× | 134.4 ms |

The engine's own floor — a one-paragraph page through the same command — is
**24.4 ms**, so most of a small page's number is the process, not the page.
Chromium's warm median over the six pages is **160.8 ms**; the
difference between a page's cold and warm numbers is the browser's start-up,
not the page's work. The ratios are **not** a claim that the frames agree:
`tools/real_pages/` records 0 exact matches in 19 comparable frames, and this
target times painting, it does not grade pixels.

**Still open:** a page that animates is timed to its **first frame** and no
further. Hextris is painted after 349.8 ms and named under the table as painted
with callbacks still due; a steady-state measurement (frames per second, the
cost of one more frame) does not exist, and there is no mode that runs a page
for a number of frames. The first frame is also earlier in a page's own intro
than Chromium's post-load screenshot — the Hextris wordmark is fainter and its
"Play!" is not drawn yet — so a reader must not read the 0.28× as the same
paint. A per-stage split (parse, style, layout, paint, PNG) would say which
fifth of a page's milliseconds is which; today the tool reports the whole and
the floor. There is no CI gate:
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
`docs/findings/1030-a-page-that-animates-spends-the-wall-limit.md`,
`docs/phases/1049-a-page-that-animates-is-painted-at-its-first-frame.md`,
`docs/findings/1049-the-settle-budget-was-spent-only-by-waiting.md`

## Note

`python3 tools/bench/bench_pages.py build/litebird --runs 3` is the run above;
`--self-test` checks the arithmetic, the page-name-to-file mapping and the
arguments without an engine. The pages are captured into `build/real-pages`
from `codeload.github.com` on first use by `tools/real_pages/capture.py`, and
Chromium is installed into `build/reference` by
`tools/reference/diff_reference.py`; both are untracked. Nothing is fetched
from the network while a page is timed: the engine reads the tree through
`--map-origin`, Chromium through `127.0.0.1`, and both read the same bytes.
