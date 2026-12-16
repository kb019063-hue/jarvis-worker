# Phase 975's probes: the browser's answers, and the timing

Everything here was measured on **Chromium 158** (the browser `tools/watch/chrome.sh`
puts in `build/reference`), on `main` at `284f44a39`, on the branch's
baseline `723fa3c`, and on the branch as it now stands. Each `*.txt` is one engine's
output for one script; `score.py` says what each engine gets right.

| file | what it is |
| :--- | :--- |
| `h.html`, `h.js` | the H page: 2,197 `getImageData` questions (group H of 10 December) |
| `h.chrome.txt` | the browser's answers to `h.js` (the oracle) |
| `ag.js`, `ag.chrome.txt` | the A–G page: 1,232 questions, the script of 9 December (landing session, 7561688661) |
| `coverage.js`, `coverage.chrome.txt` | a triangle's edge swept across one pixel in 1/64 steps, in the 49's family: 128 cells |
| `control.js`, `control.chrome.txt` | `fillRect`, clip and triangle at fractional edges |
| `fillrect.js`, `fillrect.chrome.txt` | a fine sweep of `fillRect`'s fractional left and top edges |
| `time.js` | the timing rows, three runs each (`time.*.txt` are the medians) |
| `score.py` | scores an engine's output against the browser's, and against `main` |

## Reproducing

    # the browser's answers (about 9 s warm)
    WATCH_SANDBOX="$PWD" WATCH_STATE=/tmp/w bash tools/watch/chrome.sh docs/probe-975/h.html docs/probe-975/h.js > h.chrome.txt

    # an engine's answers, and the score against the browser and against main
    build/litebird --run-script docs/probe-975/h.js docs/probe-975/h.html > h.branch.txt
    python3 docs/probe-975/score.py docs/probe-975/h.chrome.txt docs/probe-975/h.main.txt h.branch.txt

`main` is `git worktree add --detach /tmp/mainwt origin/main`, built the same way.

## Results

**The H page (2,197 lines)**, `score.py`:

| engine | right | mended (vs main) | LOST (vs main) |
| :--- | ---: | ---: | ---: |
| `main` `284f44a39` | 1,102 | — | — |
| `723fa3c` (baseline for this round) | 1,449 | 396 | 49 |
| branch (this round) | 1,449 | 396 | 49 |

The branch's answers on all 2,197 lines are the same as `723fa3c`'s.

**The A–G page (1,232 lines)**:

| engine | right | mended | LOST |
| :--- | ---: | ---: | ---: |
| `main` | 765 | — | — |
| `723fa3c` and branch | 990 | 227 | 2 |

The two LOST lines are the same two in both: `D arc rgb(200,100,50) over nothing at 5,6` and `D line 1.5 wide rgba(0,0,255,0.5) over rgba(200,100,50,0.5) at 3,3`, each one unit out in one channel.

**The coverage probe (128 cells; `coverage.js`):**

| engine | cells differing from the browser |
| :--- | ---: |
| `main` `284f44a39` | **120 of 128** |
| `723fa3c` | 88 of 128 |
| branch | 88 of 128 |

**Correction.** Earlier notes said `main` and `723fa3c` answered every one of these
128 cells identically. That came from a binary that was not `main` (a relinked copy of
the branch), and it was wrong. The figures above are from the real `main`.
The branch is closer to the browser on this family than `main` is, not the same.
The 88 remaining cells are the quarter-step banding described below.

**The fillRect edge (`fillrect.js`, 10 lines):** `main` 4 right, the branch 4 right, the same six lines wrong.
Chromium antialiases a fractional `fillRect` edge: `fillRect(3.5, …)` paints its
edge column `228,178,152`. Both engines snap the edge to a whole pixel instead and
leave that column the background. This is a fault both have, so the branch does not add to it.

**The control (`control.js`, 11 lines):** `main` 5 right, the branch 4 right. The
one line the branch loses is `B clip x=3.5 a=0.5`: the browser `214,139,101`,
`main` `214,139,101`, the branch `214,139,102`. The baseline `723fa3c` has the same
`102`, so the branch did not cause it. It is not in the landing session's counts.

**What the coverage probe shows.** On Chromium, a triangle edge's coverage is
banded: across the sweep the out alpha takes four values (176, 164, 152, 140 at
`globalAlpha` 0.5), i.e. the browser's coverage is quantised in quarter steps. The engines
sweep continuously. This is why the 49 losses are all partial coverage.

## Timing

Milliseconds, the median of three runs, `time.js` on the same machine (2 cores,
idle), `main` `284f44a39`, `723fa3c`, branch. The ratio is branch over main.

| workload | main | 723fa3c | branch | ratio |
| :--- | ---: | ---: | ---: | ---: |
| 40 circles of radius 400 filled on 1000 by 1000, translucent | 1350 | 4404 | 1288 | 0.95 |
| the same, opaque | 1034 | 4089 | 812 | 0.79 |
| 3,000 triangles filled on 64 by 64 | 367 | 1403 | 418 | 1.14 |
| 200 lines 5 wide stroked across 1000 by 1000 | 130 | 480 | 133 | 1.02 |
| a path of 2,000 segments filled 20 times on 800 by 800 | 400 | 2276 | 304 | 0.76 |
| 40 clips to a circle, each with a `fillRect`, on 1000 by 1000 | 1704 | 8118 | 1207 | 0.71 |
| 500 shapes of `arcTo` and a bezier, filled and stroked, on 400 by 400 | 4802 | 20439 | 3693 | 0.77 |
| a clip of a triangle and 2,000 small `fillRect`s under it, on 200 by 200 | 14 | 82 | 20 | 1.43 |
| 60 translucent `fillRect`s of 1000 by 1000 | 4408 | 3875 | 3603 | 0.82 |
| 60 opaque `fillRect`s of 1000 by 1000 | 44 | 46 | 45 | 1.02 |
| 300 lines of text filled on 800 by 600 | 96 | 92 | 92 | 0.96 |

The eight coverage rows are the ones the landing session asked about (its note of 14 December, 7712614594). All are within
1.5 times `main`. The smallest margin is the clipped small fills at 1.43, on a 14 ms baseline.

## What changed to get here

The coverage was costing 4 to 16 times `main`'s because each row was cut into 64
sub-scanlines, and each sub-scanline tested every edge of the path. Three changes
(in `src/render/Canvas2D.cpp`):

1. **Sub-scanlines: 64 → 16.** The phase note already recorded that "sixteen,
   thirty-two and sixty-four scanlines all answer the same page; sixteen is kept",
   but the constant had stayed at 64. The H page, the A–G page and the 956 suites
   all give the same answers at 16.
2. **Each row only tests the edges that reach it** (`RowEdgeCursor`). The crossing
   test is the same; the edges it is run on are the ones that can cross.
3. **A pixel a span covers wholly is counted, not summed** (`RowCoverage`). Only the
   two ends of a span are summed, and the whole pixels between them are a run in a
   difference array.

The landing session's note offered two ways to meet its "no more than one and a half
times `main`" (an exact area per row, or fewer samples). The one measured here is fewer
samples, 16 instead of 64; the exact-area version is not built.

## Notes

- The "ag" page's script comes from a GitHub comment, not from the repository. It is copied here so the count can be made again.
- `h.chrome.txt`, `coverage.chrome.txt`, `control.chrome.txt`, `fillrect.chrome.txt` and `ag.chrome.txt` are the browser's answers, kept so `score.py` can run without a browser. They can be regenerated with `tools/watch/chrome.sh`.
- The probe scripts from earlier rounds (`cov.js`, `ctl.js`, `fr.js`, `sweep.js`, `tbl.js`, `hit.js`, the wider-store copies and the five copies of the H answers) are out of the tree. They are in history: `afd792d25` and `723fa3c`.
