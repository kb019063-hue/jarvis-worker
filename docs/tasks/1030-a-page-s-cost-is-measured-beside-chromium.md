# A page's cost is measured beside Chromium

**A page's cost is measured beside Chromium** since Phase 1030
([phase](../phases/1030-a-page-s-cost-is-measured-beside-chromium.md),
[finding](../findings/1030-a-page-that-animates-spends-the-wall-limit.md)):
`make bench-pages` (`tools/bench/bench_pages.py`) opens seven of the real pages
`tools/real_pages/` freezes — the PEP 8 and PEP 257 articles, `git-add.html`,
Mothereff's byte counter and Punycode editor, 2048 and Hextris — and times a
fresh engine process from the first byte of the file to a painted 800×600 PNG.
The same seven pages are served to Chromium 158 from a loopback server, timed
cold (a fresh browser process per run, as the engine is) and warm (one browser,
a fresh page per run, for context only). Medians of three interleaved runs on
the tree of Phase 1049, which is also where Hextris stopped being a page the
engine could not time at all: a page is given one counted animation frame, and
the only thing that stops work always due at once is the pair of 20,000 turns
and 250 ms, instead of running to the 10 s wall limit (the frame is a count, so
a page that settles paints the same picture on every machine; the pair is only
a stop for a page that never yields)
([phase](../phases/1049-a-page-that-animates-is-painted-at-its-first-frame.md),
[finding](../findings/1049-the-settle-budget-was-spent-only-by-waiting.md)).

| page | HTML | engine | Chromium cold | ratio | Chromium warm |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `pep-0008` | 121,592 B | 224.6 ms | 511.2 ms | 0.44× | 193.3 ms |
| `git-add` | 54,503 B | 130.6 ms | 312.7 ms | 0.42× | 132.7 ms |
| `byte-counter` | 1,202 B | 57.0 ms | 427.4 ms | 0.13× | 134.6 ms |
| `2048` | 3,988 B | 41.4 ms | 364.2 ms | 0.11× | 185.9 ms |
| `hextris` | 11,710 B | 295.3 ms | 1,019.0 ms | 0.29× | 602.1 ms |
| `punycode` | 992 B | 63.1 ms | 356.4 ms | 0.18× | 131.6 ms |

The table above is the Phase 1030 record. Since #1822, the default set also
includes `pep-0257`, another article already named in `tools/real_pages/pages.json`.
On benchmark commit `7fedec9b8`, three runs gave **140.7 ms** for the
engine, **526.7 ms** for Chromium cold and **170.5 ms** for Chromium warm;
the ratio was **0.267×**, with all three Chromium samples complete. Its HTML is
**28,502 B**. This is an additional diagnostic row, not a replacement for the
historical measurements above.

The engine's own floor — a one-paragraph page through the same command — is
**25.5 ms**, so most of a small page's number is the process, not the page.
Chromium's warm median over the six pages in that record is **160.2 ms**; the
difference between a page's cold and warm numbers is the browser's start-up,
not the page's work. The ratios are **not** a claim that the frames agree:
`tools/real_pages/` records 0 exact matches in 19 comparable frames, and this
target times painting, it does not grade pixels.

**Steady state and a per-stage split are measured since #1444** (Nightjar,
December 2026; tooling — no phase, no finding, because no scoreboard moves).
The bench gains `--frames N` and the engine's one-shot host the switches that
answer it. `--frames=N` runs N animation frames past the first, each one the
way the settle ran (a counted frame a turn) and each timed the way the first
was timed — the frame's callbacks, then style, layout, display list, raster;
no PNG is written for a steady frame — and prints one line on stdout the bench
reads (`steady: requested= run= skipped= median_ms= mean_ms= min_ms=
max_ms=`, with the per-stage medians on a `steady-stages:` line). `--stages`
splits the first paint the same way (`stages: load_ms= settle_ms= style_ms=
layout_ms= display_ms= raster_ms= png_ms=`). Chromium is asked for the same N
through `page_time.cjs --frames N`, which wraps `requestAnimationFrame` before
the page's scripts run, so the reference's number is the page's own work
inside its frame callbacks, and the space between the frames' own timestamps,
which is the display's tempo. The quantities are named, not equated: the
engine's frame re-lays the page out and re-rasters the viewport, the
reference's is the callback body only. `fps` is derived from a median and
printed as derived. A static page schedules no frame; the engine answers
`run=0 skipped=1` and the reference no steady fields at all, and nothing is
invented for either. A page that never yields is ended by the same wall limit,
with a line on standard error.

Measured on this tree (`bfffbc9` + the pull request), `--runs 3 --frames 40`,
this sandbox (milliseconds are the machine's; the Phase 1030 table's ratios
are the record's, not these): Hextris runs its 40 frames and answers an
engine frame of **90.83 ms** median (11.0 a second, derived; the frame's
stages: callbacks 0.02, style 2.2, layout 12.2, display 0.0, raster 38.6)
against Chromium's **0.20 ms** of page callback work at 59.9 a second — the
engine's animation cost lives in the pipeline around the callbacks, not in
the callbacks. 2048 answers **18.15 ms** (55.1 a second) against **1.05 ms**
at 60.2 a second, and ran 1 of its 40 frames: its loop schedules one more
frame after the intro and then idles for input, which is the page's own
behaviour and is reported rather than smoothed over. The four static pages
answer `run=0` on both engines. The first-paint split says where an opening
page's milliseconds are: on `pep-0008`, load 59.6, layout 159.0, raster 58.5,
PNG 15.9 of the engine's 316 ms.

**Still open:** a page that animates is still opened only to its first frame
in the *ratio* — Hextris's 0.28× compares its first frame with Chromium's
post-load screenshot, which is a few frames later in the same intro (the
wordmark fainter, its "Play!" not drawn yet), so a reader must not read it as
the same paint. The steady numbers compare work per frame, not pixels: no
mode says whether the engine's Nth frame looks like the reference's, and
`tools/real_pages/`'s finding stands. A gate is not run unless
`BENCH_PAGES_MAX_RATIO` exists and `make bench-pages` leaves it empty. When it
is set the gate fails closed — a missing Chromium sample, a page the wall limit
stopped, no reference at all, or `--runs 0` is a failure, not a pass — and an ungated run
that lost samples still reports `chromium_failed_samples` and prints a `*`. Seven
pages from five publishers are a diagnostic sample, not an estimate of the
web; more pages, and a fresh capture of the same five sources, are open. The
JavaScript lane is still `make bench-js-core`'s: this slice did not change it,
and its ratio includes both process starts (Node's is ~23 ms against the
engine's ~4 ms there), so it is a floor, not a measurement of the evaluator.
The stage split's `load_ms` is the page's parse and its load-time scripts in
one, because the host loads the page as one call; splitting parse from script
evaluation would want a hook inside `load_page` and is not here.

## Files

`tools/bench/bench_pages.py`, `tools/bench/page_time.cjs`,
`src/main.cpp` (`--frames`, `--stages`, the steady loop, the stage split),
`docs/tasks/1030-a-page-s-cost-is-measured-beside-chromium.md`

## Described in

`docs/phases/1030-a-page-s-cost-is-measured-beside-chromium.md`,
`docs/findings/1030-a-page-that-animates-spends-the-wall-limit.md`,
`docs/phases/1049-a-page-that-animates-is-painted-at-its-first-frame.md`,
`docs/findings/1049-the-settle-budget-was-spent-only-by-waiting.md`

## Note

`python3 tools/bench/bench_pages.py build/litebird --runs 3` is the run above;
`--self-test` checks the arithmetic, the page-name-to-file mapping, the frozen
manifest entries for the default pages and the arguments without an engine.
The pages are captured into `build/real-pages`
from `codeload.github.com` on first use by `tools/real_pages/capture.py`, and
Chromium is installed into `build/reference` by
`tools/reference/diff_reference.py`; both are untracked. Nothing is fetched
from the network while a page is timed: the engine reads the tree through
`--map-origin`, Chromium through `127.0.0.1`, and both read the same bytes.
