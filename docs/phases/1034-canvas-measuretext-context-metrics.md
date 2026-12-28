# Phase 1034: Canvas `measureText` uses the context's baseline and alignment

Phase 1026, [finding 1034](../findings/1034-canvas-measuretext-ignored-context-state.md).

## What was wrong

`measureText()` without an argument was treated as empty text, and the host
conversion used for its argument turned `Symbol()` into diagnostic text rather
than throwing. Measurement also reported ink bounds from the pen origin and
always treated the alphabetic baseline as zero, regardless of `textAlign` and
`textBaseline`.

## What changed

Both DOM context bindings now require the argument and use JavaScript
`ToString` for its WebIDL `DOMString`; missing input and a Symbol throw
`TypeError`, while explicit `undefined` and `null` are converted normally.
The native `CanvasRenderingContext2D::to_js_value` path follows the same rule.

The renderer now measures left/right from the current alignment point,
resolving `start` and `end` through `direction`. It rebases actual ink,
font-box and em-box ascent/descent plus hanging, alphabetic and ideographic
baseline distances using the same baseline displacement that `fillText` and
`strokeText` use. `width` remains the natural advance. The readonly
`TextMetrics` snapshot exposes the measured alphabetic-baseline distance.

A new standalone suite covers required/converting arguments, all baseline
modes, right/center alignment, direction-sensitive `start`/`end`, width
stability, HTML and offscreen contexts, and the native context adapter. The
existing generated TextMetrics page is widened with the same argument and
state questions. Its old legacy assertions now expect bounds and baseline
values relative to the selected context state.

## Verification

- `make -j2 all`: build completed.
- `make -j2 suite SUITE=tests/suites/1034-measure-text-arguments-alignment-baselines.cpp`:
  the new suite passed.
- `make -j2 test`: **952 engine suites passed**, plus **114/114** cross-origin
  checks.
- Chromium 158 comparison, with a binary built from `origin/main` at
  `ac71d0ad` in `/tmp/measuretext-main`:
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch1034 TRY_LOT=build/litebird bash tools/watch/try.sh tests/canvas/1019-textmetrics`
  → **634 lines**, main 216 differing, candidate 184; **32 mended, 0 LOST**.
- Re-generated the separate **202-question TextMetrics page** documented in
  #1019's generator note into ignored `build/measuretext-1026-generated/` and
  ran it through the same Chromium/main/candidate harness:
  `WATCH_SANDBOX=$PWD WATCH_STATE=/tmp/watch1034 TRY_LOT=build/litebird bash tools/watch/try.sh build/measuretext-1026-generated/tm`
  → **203 output lines** (202 questions plus the completion marker), main 26
  browser differences, candidate 21; **5 mended, 0 LOST**. The five are the
  missing-argument and Symbol `TypeError`s, baseline movement, and center/right
  alignment checks. The 21 remaining are the pre-existing TextMetrics surface
  differences listed by the harness, including the HTML em-height attributes.
- `make -j2 asan-suite SUITE=tests/suites/1034-measure-text-arguments-alignment-baselines.cpp`:
  the focused suite passed under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make -j2 conformance`: **1,973/1,973**; `make -j2 js-conformance`:
  **1,154/1,158** (four existing failures, zero crashes/timeouts);
  `make -j2 dom-conformance`: **678/678**; `make -j2 url-conformance`:
  **1,188/1,188**; `make -j2 xml-conformance`: **1,718/1,718**.
- `make -j2 wpt`: **9,570/9,824** subtests, all **254** failures listed,
  zero unlisted failures.
- `make -j2 diff-trees`: four runs of **1,500 pages**, zero tree differences
  from corrected parse5 in each. `PYTHONPATH=build/measuretext-python-deps
  make -j2 diff-xml`: **4,000** XML documents, zero differences where the
  references agree; **3,000/3,000** round trips preserved the tree.
- `make -j2 fuzz`: **0 findings** across parser, layout/render pipeline, XML,
  media, CSS Color, Brotli and network mutation runs.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base
  origin/main`, and `git diff --check` passed.

## Boundary

Baseline displacement is shared with the renderer's existing drawing model,
which uses the selected font's ascent/descent and approximations for the
non-alphabetic baselines. The absolute vertical metrics remain font-dependent;
this phase does not change font selection, shaping, glyph advances or natural
measured width.
