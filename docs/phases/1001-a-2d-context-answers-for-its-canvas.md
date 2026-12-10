# Phase 1001: a 2D context answers for its canvas

## What was wrong

An HTML or offscreen canvas cached its 2D context, but the context had no way
back to the canvas. `ctx.canvas` was undefined; reading its dimensions,
serializing it or passing it to another context's `drawImage` failed. The
contexts also had no interface prototypes.

## What changed

`DomHtmlBindings.cpp` registers nonconstructible `CanvasRenderingContext2D`
and `OffscreenCanvasRenderingContext2D` interfaces. Their enumerable,
configurable, getter-only `canvas` members return the original wrapper from
an internal traced slot, with separate receiver brands. Each new DOM 2D
context receives its realm's prototype and its owner's wrapper once. Cached
contexts, bitmap allocation, resize/reset and drawing implementations are
otherwise unchanged. The offscreen context constructor is also exposed in
non-Window realms beside `OffscreenCanvas`.

The owner slot is a collector-visible edge, not a native strong capture or a
weak reference. A context keeps a detached canvas alive, but their cycle can
be collected. Testing this exposed existing opaque self captures in HTML
context `reset`/`save`/`restore`; the necessary self references now use the
engine's traced native payload captures, with no redundant self edge in
`save`. Extracted methods retain their original context as before.

## Verification

The native suite fails before the fix at the first `x.canvas === c` assertion
(`defc9d5a` production objects), and passes on `8738e52d`. It covers identity,
prototypes and descriptors, wrong receivers, strict/sloppy assignment,
attachment/removal, cached contexts, resize/reset, PNG serialization,
`drawImage`, live owner retention, realm separation, non-Window offscreen
contexts, reclamation of unreachable context/owner cycles, and actual classic
and module workers (including the constructor mirrored onto their separate
`self` object by one line in `Worker.cpp`). The extended suite passes on
`2d4940e8`.

Reproduce the focused checks:

```sh
make -j2 suite SUITE=tests/suites/1001-a-2d-context-answers-for-its-canvas.cpp
# After pushing:
make -j2 asan-suite SUITE=tests/suites/1001-a-2d-context-answers-for-its-canvas.cpp
python3 -m pip install --target build/1001-python-deps Pillow==12.0.0
PYTHONPATH=build/1001-python-deps python3 tests/canvas/check_1001.py --main build/1001-main --candidate build/litebird
```

The independent trial runs the same questions in pinned Chromium 158, the
base binary and the candidate. Its separate HTML page paints twelve cells
through owner-dependent operations; actual PNGs are independently decoded,
sampled and compared in full, not inferred from `getImageData` or paint dumps.
On `8738e52d` production code (with the harness corrected to use the engine's
fixed 800×600 viewport), Chromium `158.0.8127.0` gave:

| Independent observation | Main `defc9d5a` | Candidate | Mended | LOST |
| --- | ---: | ---: | ---: | ---: |
| Script answers | 17/134 | 134/134 | 117 | 0 |
| Actual PNG samples | 0/108 | 108/108 | 108 | 0 |

The candidate's entire 800×600 RGBA image equals Chromium's, not just the
sampled locations. Logs: `build/1001-independent.log`, `build/1001-trial/`.

### Broad checks and costs

Normal checks on the `8738e52d`/`2d4940e8` production tree:

- `make -j2 test`: 932 engine suites; 114 cross-origin checks, zero failures.
- `make conformance`: 1973/1973; JS conformance: 1154/1158, with all 90 everyday
  probes passing and zero crashes/timeouts; DOM: 678/678, everyday 68/68.
- URL: 1188/1188; XML: 1718/1718, 261 canonical forms compared.
- WPT: 9570/9824, 254 listed failures, zero unlisted failures.
- Four `diff-trees` modes: 1500 pages each, zero corrected-reference differences.
- `diff-xml`: 4000 documents, zero differences; 3000 round trips, all equal.
- Render checks: 77/78 pages match, one more fails as recorded; body-origin
  41/41 match; 45016 canvas data-URL checks agree.
- Chromium reference geometry: 34/34 pages, 293 boxes; computed-style ledger
  exact (13 existing disagreements); selector lane: 5542/5542 questions agree,
  18992 answers, zero cascade drift.
- New surrounding-DOM controls through `compare_with_jsdom.py`: 80/80 lines
  identical on both main and candidate. jsdom has no canvas backend, so it is
  not used as the rendering/2D-context oracle.

The first XML differential attempt stopped for missing `lxml`; installing
`lxml==6.0.2` under `build/1001-python-deps` and rerunning passed. No expectation,
floor or failure ledger was relaxed. Logs are `build/1001-{test,broad,broad-rest}.log`
and the per-target logs named there.

Isolated cost run (`python3 tests/canvas/cost_1001.py --main build/1001-main
--candidate build/litebird`, `build/1001-cost.log`): nine interleaved measured
runs after a warmup, with an identical copied-main control. Short allocation
batches use 4×4 bitmaps and call `gc()` between batches. Binary SHA256s and all
raw observations are in the log. Production code is `2d4940e8`.

| Common existing workload | Main median | Main-copy median | Candidate median | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| Cached context, state read, fill | 0.054019 s | 0.053544 s | 0.053092 s | −1.72% |
| Context allocation, save/restore, GC | 0.167896 s | 0.162118 s | 0.082289 s | −50.99% |

The copy differs by −0.88% and −3.44%; the small cached/draw change is noise,
not a speed claim. Allocation/GC peak RSS medians fall from 54316 KiB to
33932 KiB, consistent with fixing the opaque self capture; cached/draw RSS is
33932 KiB for all three. These are small workload costs, not browser benchmarks.

Canonical own-suite ASan/UBSan passed on `d84efd09`, after its push, via exactly
`make -j2 asan-suite SUITE=tests/suites/1001-a-2d-context-answers-for-its-canvas.cpp`.
The sanitizer build ran alone; `build/1001-asan-suite.log` ends in one suite
passed, without a sanitizer report. Explicit cycle-collection assertions
supply the ownership/leak check (the canonical command disables LSan).
The final normal repeat on `d84efd09` again passes 932 suites and 114
cross-origin checks. Strict `diff_render.py` comparisons against the pinned
main binary cover all 78 main render pages and 41 body-origin pages: **119
pages, zero differing pixels, zero errors, tolerance 0**. The final independent
browser/PNG trial repeats exactly the table above, including full-image
equality. Logs: `build/1001-final-test.log`, `build/1001-strict-pixels.log`,
`build/1001-strict-body-pixels.log`, `build/1001-final-independent.log`.

Exclusive `make fuzz` passed on the same production tree, with nothing else
running alongside it (`build/1001-fuzz.log`): 400 parser mutations; 400 pipeline
runs; 1927 XML source documents and 600 mutations; 2400 media mutations; 5009
colour inputs; 2000 Brotli mutations plus valid/refusal controls; and 57 curated
network cases plus 150 mutations. Zero findings, crashes or timeouts; all four
planted network faults caught.

`check_suites.py`, `check_docs.py --base origin/main`, and `git diff --check`
pass. The task is closed in its own file and its existing table row, with the
roadmap recording this bounded part of Canvas 2D completion. No general
canvas-completion or renderer claim is made.

## Main refresh for landing

After the first handoff, the watch ended before taking the PR. The merge
helper then required an executable-main refresh (the first such refusal
outside the watch). `af85a16e` merges main `788cc46b` cleanly; the PR was marked
WIP/draft before that refresh. No canvas implementation changed.

The new main control, `build/1001-main-788cc46b`, comes from a `git archive` of
that exact main commit under `build/1001-control`. Candidate and control
sources differ only in the three JS binding source files listed above.
Unchanged compiled objects were copied from the refreshed candidate build;
all three differing sources were rebuilt from main's source, and the control
was relinked. `build/1001-control-build.log` records exactly those three
compilations. No branch was switched or created for the control.

Fresh isolated nine-run costs (`build/1001-refresh-cost.log`, same command
with `--main build/1001-main-788cc46b`):

| Workload | Main | Main-copy | Candidate | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| Cached/draw median | 0.052309 s | 0.052445 s | 0.053449 s | +2.18% |
| Allocation/GC median | 0.166850 s | 0.164545 s | 0.080889 s | −51.52% |

Copy variation is +0.26%/−1.38%; the cached/draw shift remains within ordinary
small-run noise, not a meaningful speed claim. Allocation/GC RSS medians are
54244/54224/33976 KiB; cached/draw medians are 33976 KiB for all three.
Fresh acceptance on `af85a16e` passes **935 engine suites and 114 cross-origin
checks**, all twelve broad targets listed above with the same conformance
scores/known-failure counts, and the canonical pushed own-suite ASan/UBSan
command. Strict comparison against `788cc46b` is again **119 pages, zero
pixel differences, zero errors, tolerance 0**. The independent Chromium trial
again gives **17/134→134/134** script answers, **0/108→108/108** actual PNG
samples, **zero LOST**, and full-image equality. Logs use the
`build/1001-refresh-` prefix (`test`, `broad`, per-target, `asan`, `strict`,
`strict-body`, `independent`, `cost`). The refreshed exclusive `make fuzz`
also passes all seven lanes with the same counts and zero findings
(`build/1001-refresh-fuzz.log`); all four network fault controls are caught.
Documentation/suite shape and whitespace checks pass on the refreshed tree.
No production change followed these measurements.

## Still open

This is the associated-canvas attribute, not a migration of all existing 2D
methods from own properties onto WebIDL prototypes. OffscreenCanvas as a
`drawImage` source, transfer/detachment semantics and general canvas conformance
are outside this task. No renderer, compositing, SVG or font code changes.
