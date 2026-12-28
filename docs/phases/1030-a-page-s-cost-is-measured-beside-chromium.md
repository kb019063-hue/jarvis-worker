# Phase 1030: a page's cost is measured beside Chromium

## What was wrong

The benchmarks measured stages and never a page. `make bench-js-core` timed
scripts, `bench-floats` float placement, `bench-styles` inline words,
`bench-css` a tokenizer's whitespace; the real-pages lane measured whether a
task could be completed and whether the pixels matched. Nothing answered the
question a reader of ROADMAP.md's "real pages" wave actually asks: what does
**one page**, from its first byte to a painted frame, cost here, and beside a
browser on the same bytes?

The first answer the new benchmark gave was wrong in an instructive way:
Hextris came out at **8.35×** Chromium because the engine had spent its full
10 s wall limit with callbacks still due and exited 0. That is
[finding 1030](../findings/1030-a-page-that-animates-spends-the-wall-limit.md);
the tool now withholds the ratio of a page it stopped.

## What changed

`tools/bench/bench_pages.py`, and `make bench-pages`. Six pages the repository
already freezes for `tools/real_pages/` — the PEP 8 article, `git-add.html`,
Mothereff's byte counter and Punycode editor, 2048 and Hextris, from five
publishers at the revisions in `pages.json` — are served to both engines from
one local tree: the engine through `--map-origin`, Chromium 158 through a
loopback server started by the tool. Nothing is fetched while a page is timed,
so both read the same bytes.

Per run, for both engines: a fresh process, the page, its stylesheets and
scripts, the load event, and an 800×600 PNG. Launch is inside the window, since
opening a page is what is being compared; the browser package's one-time
binary extraction is not. Chromium is also timed warm — one browser, a fresh
page per run — and that number is context, never the denominator. The engine's
floor is measured too: the same command on a one-paragraph page.

**The report had to be mended before it was believed.** In the landing
session's trial on 10 December, a three-run byte-counter sample lost one
Chromium launch, and the run still printed a ratio and exited 0; a mocked
one-of-three run passed `--max-ratio 1.5` the same way, and a run with no
reference at all passed a gate that had nothing to gate. The tool now counts
what it got — `chromium_samples`, `chromium_failed_samples` and
`comparison_complete` are in the JSON — prints a `*` and a note when a ratio is
over fewer samples than `--runs` asked for, and fails **closed**: a gated run
fails when a sample is missing, when the page was stopped at the wall limit,
and before it starts when no reference is available, and when the table is empty because
`--runs` asked for no samples (`--runs` must now be at least 1). An ungated run
may still be partial, and says so.

`tools/bench/page_time.cjs` is the Chromium half (`--warm` for the warm run);
it now prints a failed launch's message rather than `[object Object]`.
`bench_pages.py --self-test` checks the median, the directory-to-`index.html`
mapping and the engine arguments without a binary. The pages are captured into
`build/real-pages` on first use by the existing `capture.py`, and Chromium is
installed into `build/reference` by the existing `diff_reference.reference_root`
— untracked, as both already are.

## The numbers

Medians of three interleaved runs, on the tree of `a65a8f5f`, 2 vCPU:

| page | HTML | engine | Chromium cold | ratio | Chromium warm |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `pep-0008` | 121,592 B | 274.4 ms | 602.9 ms | 0.46× | 215.0 ms |
| `git-add` | 54,503 B | 148.7 ms | 329.3 ms | 0.45× | 148.0 ms |
| `byte-counter` | 1,202 B | 70.2 ms | 483.1 ms | 0.15× | 152.0 ms |
| `2048` | 3,988 B | 45.8 ms | 433.2 ms | 0.11× | 168.7 ms |
| `hextris` | 11,710 B | 10,303.3 ms | — | stopped | — |
| `punycode` | 992 B | 73.4 ms | 377.0 ms | 0.19× | 139.7 ms |

Engine floor (a one-paragraph page, same command): **26.6 ms**. Chromium's warm
median over the five static pages: **152.0 ms**; the cold-warm difference is
the browser's start-up.

The JavaScript lane, unchanged this phase, is `make bench-js-core` on the same
tree: **median 12.9× Node, worst 22.7×** (property loop), total **3,076.2 ms**
against Node's ~263 ms. Its ratio includes both process starts, and they are
not equal: the engine's `--run-script` floor measured **4.1 ms**, Node's
**22.9 ms** (medians of seven). That makes the published ratio a floor on the
evaluator's distance, not the distance itself; the cases are too short to
subtract the starts without the subtraction being noise, so this phase quotes
the raw ratio and says what it contains rather than invent a second one.

## What the numbers say, and do not

- Cold page-open is not where the gap is for these documents. A 26.6 ms floor
  and a parse/style/layout/paint pass that is linear in the document beat a
  browser's 180–390 ms start; against a warm browser the five static pages are
  between 0.5× and 2×.
- What the engine does not have is the part the frames show: the pixels are
  not equal (`tools/real_pages/` records 0 of 19), and one page cannot be
  timed at all because its animation never goes quiet.
- The evaluator remains the deep gap: four to twenty times Node on a whole
  command, and the command's clock flatters the engine by both starts.

## Verification

```
make bench-pages BENCH_PAGES_RUNS=3
python3 tools/bench/bench_pages.py build/litebird --self-test        # 12 checks
python3 tools/bench/bench_pages.py build/litebird --runs 3 --json build/bench-pages/pages.json
```

The PNGs both engines wrote are left in `build/bench-pages/` (untracked) so a
reader can see that "faster" does not mean "the same". `--max-ratio` gates a
run and fails closed; `make bench-pages` leaves it empty unless
`BENCH_PAGES_MAX_RATIO` is set. The six gate cases (inside the limit, over it,
two missing samples, no ratio, stopped at the wall limit, an empty table) are in
`--self-test`,
and a mocked run of one Chromium sample out of three with `--max-ratio 1.5`
exits 1 with `chromium_failed_samples: 2` in its JSON.

## Still open

A first-frame mode for the CLI, or a way to time a page whose timers never go
quiet, is a task of its own
([task](../tasks/1030-a-page-s-cost-is-measured-beside-chromium.md)). So are a
per-stage split, a CI gate, more pages than six, and the JavaScript lane's own
floor problem.
