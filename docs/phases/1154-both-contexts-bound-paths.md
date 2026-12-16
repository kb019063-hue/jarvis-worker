# Phase 1154: both contexts bound paths

## What was wrong

`beginPath` and `closePath` were own renderer bridge closures on HTML and
offscreen 2D contexts, missing from their interface prototypes. Borrowing one
changed the captured context, not the receiver. ROADMAP Wave 1's Canvas2D
completion and the canvas-interface parent task remain open; this phase is
only these two zero-argument path-boundary operations.

## What changed

`src/js/DomHtmlBindings.cpp` installs shared length-zero nonconstructible
operations on each realm-local context prototype, checks native context plus
that interface's owner slot, and invokes the unchanged native boundary method.
Association removes the corresponding own closures. No renderer, geometry,
numeric path conversion, save/restore/reset or other interface member changes.
No new result allocations, intrinsic slots or native owner captures are needed.

## Verification

Baseline: `e93bf3d5d9cc65440c34a09b5b224249d678aa41`; source: `99288e6`.
Browser: Chromium 158 (the repository's `tools/watch/chrome.sh`). Build a main
binary before the source change and retain it as `build/1154/pm/litebird`.

```
make -j2 all
make -j2 suite SUITE=tests/suites/1154-both-contexts-bound-paths.cpp
PYTHONPATH=build/python python3 tests/canvas/check_1154.py \
  --main build/1154/pm/litebird --candidate build/litebird
```

The suite was red on main at the first shared-operation assertion, green with
this source. It checks identity/descriptors/construction, forged/inheriting/
cross-interface receivers, null prototypes, ignored extras, prototype patching
and deletion, actual receiver state, empty/repeated close, native raster and
Path2D independence, cross-realm borrowing and retained receivers after realm
release, GC owner reclamation, documentless offscreen use, and **completed**
classic and module worker messages, errors and termination.

Independent answers:

| Page | Readings | Mended | LOST | Remaining wrong |
|---|---:|---:|---:|---:|
| own path boundaries | 143 | 92 | 0 | 0 |
| historical dash | 143 | 0 | 0 | 3 |
| historical measurement | 151 | 0 | 0 | 2 |
| historical TextMetrics | 634 | 0 | 0 | 184 |
| historical gradient factories | 929 | 0 | 0 | 0 |
| historical pattern factories | 110 | 0 | 0 | 0 |
| removed-frame **control** | 19 | 3 | **3** | 6 |

All 30 native path/state/raster readings are unchanged. The five historical
answer maps are identical to main (including all 360 renderer metric readings).
The own actual PNG is 480,000/480,000 exact against Chromium, 32,000 mended,
zero lost. The 320×20 native stroke band is byte-identical to main. The five
historical actual PNGs are byte-identical to main and exact against Chromium.
Offscreen pixels are copied through `getImageData`/`putImageData`, not the
unsupported offscreen-source door of `drawImage`.

### Removed-frame control: classification required before landing

Run `tests/canvas/1154-removed-frame.js` with the ordinary
`1154-path-boundaries.html`, in all three engines. Results are explicitly
counted by `check_1154.py`, not excluded or marked standard-leading.

| Reading | Browser | Main | Candidate |
|---|---|---|---|
| HTML removed after saved begin | false | false | true |
| Offscreen removed after saved close | true | true | false |
| Offscreen removed after saved begin | false | false | true |
| HTML removed saved measureText type (control) | object | undefined | undefined |
| Offscreen removed saved measureText type (control) | object | undefined | undefined |

The first three are the lost readings. The context's saved `isPointInPath` and
`isPointInStroke` read actual native path state, so a no-op is not counted as a
successful invocation merely because its return is still undefined. HTML's
path is cleared on removal by Chromium, but retained on main: this also leaves
an already-wrong reading and mends one close reading accidentally. The two
live-local begin operations mend the missing prototype door. No guard workaround
is added: the three losses reach the unchanged `make_function` dead-realm guard,
as shown on main by the shared `measureText` control in each interface.
Task 1111 names the root. **Lander must classify and record these new cases
under the existing-fault/another-door rule, or return the PR; the previous
1139 decision is evidence, not permission for this head.**

### Normal regression gates

Source `99288e6` passed locally:

- `make -j2 test`: 1043 engine suites; 114 cross-origin checks, zero failures.
- `make conformance`: 1973/1973.
- `make js-conformance`: 1154/1158; 90/90 everyday probes, no crash/timeout.
- `make dom-conformance`: 678/678; 68/68 everyday probes, no crash/timeout.
- `make url-conformance`: 1188/1188.
- `make xml-conformance`: 1718/1718.
- `make wpt`: 9570/9824; 254 listed, zero unlisted failures.
- `make diff-trees`: four 1500-page lanes, zero differences from corrected parse5.
- `PYTHONPATH=build/python make diff-xml`: 4000 differentials, zero DIFFER;
  3000 round trips unchanged.
- `make render-conformance`: 77/78 plus 41/41; one recorded RTL-inline failure;
  45016/45016 canvas checks. No floor or expectation was changed.

### Controlled costs

Run **alone**, pinned to one core, one warmup plus 17 measured rotations of
main / byte-identical main-copy / candidate (source `99288e6`):

```
python3 tests/canvas/cost_1154.py --main build/1154/pm/litebird \
  --candidate build/litebird --repeats 17
```

| Work | Main median | Main-copy median | Candidate median | Candidate vs main |
|---|---:|---:|---:|---:|
| 160000 begin/move/line/close sequences, both interfaces | 0.267431088 s | 0.269438539 s | 0.327461759 s | +22.447% |
| 16000 closed-rectangle strokes, both interfaces | 0.535421882 s | 0.537553495 s | 0.552472342 s | +3.184% |

The first adds about 0.375 microseconds per sequence (two shared receiver-checked
boundary calls); the drawing neighbour adds about 1.066 microseconds per
stroke. Main-copy differs +0.751% / +0.398%. Median RSS is 35208 KiB in all
six cells; checksums agree (160000 / 16000). These are measured costs, not a
claim of no overhead. Short batches call `gc()` between them.

### Focused sanitizer and strict rendering

After push `16720a65`, the canonical own-suite command
`make -j2 asan-suite SUITE=tests/suites/1154-both-contexts-bound-paths.cpp`
passed, no ASan/UBSan report. The target disables leak detection. No
sandbox-wide sanitizer suite, `make asan`, `asan-unit` or `make deep` was run.

Strict `make diff-render BEFORE=build/1154/pm/litebird AFTER=build/litebird`
and the same with `DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'`
passed: **78 + 41 pages, zero differences, zero errors, tolerance zero**,
including the recorded browser disagreement rather than hiding it.

### Exclusive fuzz

With nothing else running beside the fuzz target, the seven parts passed
against the sanitizer build:

```
ASAN_OPTIONS=detect_leaks=0 make -j2 BUILD_DIR=build-asan \
  CXXFLAGS='-std=c++20 -O1 -g -fno-var-tracking -Wall -Wextra -Iinclude -MMD -MP -fsanitize=address,undefined -fno-omit-frame-pointer' fuzz
```

400 parser mutations; 400 pipeline runs; 1927 XML documents plus 600 mutations;
2400 media cases; 5009 colour inputs; Brotli 53 valid, 49 cap, 6 invalid plus
2000 mutations; network 57 curated plus 150 mutations, **4/4 planted faults
caught**. Zero findings, crashes or sanitizer reports. The repository permits
these parts, not a sandbox-wide sanitizer unit run.

`check_suites.py`, `check_docs.py --base origin/main`, and `make check-numbers`
also pass; the suite-count refresh is left to the landing session. All planned
local acceptance is complete. The removed-frame classification/record condition
above is still explicit; green checks alone do not grant that decision.

## Still open

The parent task is not closed. Other context/Path2D/worker members, native
geometry and hit-test gaps, numeric conversions, dash/setter/state mirrors,
missing offscreen reset, rendering and realm-shutdown root task1111 remain
open. No standalone bridge changes or broad legacy closure cleanup are made.
