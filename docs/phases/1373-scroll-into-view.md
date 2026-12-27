# Phase 1373 — scrollIntoView moves ancestor scrollports

## What was wrong

[ROADMAP row 19](../../ROADMAP.md), scrolling and positioning, still listed
`scrollIntoView` as open. On base `2fcd5e95f99ed8ee7c931b09f3658ffc4a49a3e3`
it shared a no-op binding with the pointer-capture placeholders. Phase 1355
had made scroll offsets real, but a target could not ask its ancestors to
reveal it.

A 30×20 target at `(160,150)` inside a 100×80 hidden-overflow port needs
`scrollLeft=90, scrollTop=150` for the default start/nearest alignment.
Chromium 158 answers that; main kept `0/0`. A false boolean asks for block-end
instead and needs `90/90`.

## What changed

Only `src/js/DomElementBindings.cpp` changes engine code. The new operation
reuses the existing scrolling area, clamping, offset storage and scroll-event
helpers. It does not change layout, painting, the scrolling-area walk, or the
existing `scroll`/`scrollTo`/`scrollBy` behavior.

- Convert the boolean-or-dictionary argument before asking for layout. Read
  inherited `behavior` first, then `block`, `container`, and `inline`, in
  WebIDL order. Defaults are start/nearest/all. Reject invalid enum strings.
- Walk scrolling ancestors from inside out. Re-measure the target after each
  move so an outer port sees the inner port's result. `container:nearest`
  stops after the first scrolling box. The document viewport is the outermost
  port. Visible and clip overflow do not establish scrollports.
- Use start/end/center/nearest interval alignment. A target spanning both
  edges is unchanged for nearest; a larger target wholly on one side uses
  the appropriate opposite edge. Clamp through the same limits as the offset
  setters.
- Expand the target by its computed scroll margins and inset the scrollport
  by scroll padding. Resolve percentages against that port's axis and mixed
  calculations with the existing Calc evaluator. Convert zoomed layout
  coordinates back to each port's CSS pixels.
- Cross shadow roots through their hosts, but stop at a viewport-fixed box:
  scrolling an outside ancestor cannot reveal it. The first wider trial
  exposed **22 fixed-target losses** in a plain DOM-parent walk; correcting
  that ancestry removed every one. The controls remain in the fixture.
- Keep the existing one-task scroll notification per changed port, with no
  new event for an alignment that changes nothing.

The reference's current interface is worth spelling out: Chromium
`158.0.8127.0` returns a **Promise resolving to `{interrupted:false}`**, not
undefined. Invalid dictionary conversion rejects rather than throwing
synchronously. This also agrees with the current
[CSSOM View operation](https://github.com/w3c/csswg-drafts/blob/main/cssom-view-1/Overview.bs).
The implementation returns that result and preserves the value thrown by an
options getter as the rejection reason. This is not a change to the other
scrolling APIs' older return behavior.

**Smooth is not complete.** An explicit smooth request, or auto under CSS
`scroll-behavior:smooth`, queues the move and leaves its promise pending until
that task completes. There is no frame-by-frame interpolation, interruption
accounting, or scrollend machinery yet. The phase does not call the queued
jump an animation. Mixed deferred/immediate ancestor moves account for the
planned inner displacement when aligning the outer port.

## Verification

Engine code at `0be1e50cc`, completed tests/cost fixture at `cf7ef3374`:

```
make -j2 all
make suite SUITE=scroll_into_view_aligns_ancestor_scrollports
one_suite: 1 suite(s) passed, each alone: scroll_into_view_aligns_ancestor_scrollports
```

The dedicated suite pins **548 reference-matching snapshots**, plus rejection,
getter-throw identity, promise-result, pending-smooth, completion and unchanged
scroll-event checks. It embeds the fixture and expected answers so it does not
need generated browser output files at test time. The 22 transformed-target
questions remain visible in the independent fixture but are not asserted as
known-wrong expected answers in the suite.

With only `DomElementBindings.cpp` temporarily restored from base `2fcd5e95`,
the suite fails on the snapshot assertion (signal 6, make status 2). Restore
the implementation, rebuild, and it passes.

The independent page is `tests/computed/1373-scroll-into-view.{html,js}`.
It uses sized boxes, not host font metrics or scrollbar widths. Its questions
cover 22 argument modes over 25 position/style cases, nested ports, lifecycle
and visibility controls, shadow hosts, options ordering and viewport edges.
Geometry and Promise admission are separate answers: returning a Promise
alone cannot turn a wrong offset into a corrected geometry answer.

```
# Saved base executable: $WATCH_STATE/pm/litebird
TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh tests/computed/1373-scroll-into-view
1373-scroll-into-view: 570 lines; differ from the browser: main 434, with it 22; mended 412, LOST 0
```

A separate adversarial boundary control is committed as
`tests/computed/1373-scroll-into-view-transform-control.{html,js}`. A target at
`top:20px; transform:translateY(-20px)` has an actual top of zero. The existing
bounding-rect getter already answers 20 on both main and this branch, while
Chromium answers zero. Calling the new operation exposes the same geometry
fault: it scrolls 20 where main's no-op and Chromium keep zero.

```
bash tools/watch/try.sh tests/computed/1373-scroll-into-view-transform-control
1373-scroll-into-view-transform-control: 2 lines; differ from the browser: main 1, with it 2; mended 0, LOST 1
```

This phase is **not zero-loss overall**. The control asks the already-broken
getter by the old door as well as the new operation. Junco relayed the person's
ruling in [the PR](https://github.com/kb019063-hue/jarvis-worker/pull/1373#issuecomment-8048925853)
and [on the board](https://github.com/kb019063-hue/jarvis-worker/pull/1378#issuecomment-8048926176):
**existing fault by another door; this phase may land with a lander-written
row and need not repair transformed geometry**. The exact lost/transformed
cases stay disclosed here and in the control fixture; the landing session,
not this author, writes the row. No special-case guard hides the exposure.

Chromium matches **548/570** fixed answers in the main fixture. jsdom does not provide a layout or
scrollIntoView oracle, so this is a Chromium comparison, not a two-reference
agreement claim. A separate awaited Chromium call confirmed the resolved
result and TypeError rejections; the native suite checks the engine's promise
microtasks and queued movement.

Broad plain checks pass, without changing floors or ledgers:

- `make -j2 test`: **1,203 engine suites**, **114 cross-origin checks**, zero
  failures.
- HTML **1,973/1,973**, JS **1,201/1,203** (the existing two), DOM **678/678**,
  URL **1,188/1,188**, XML **1,718/1,718**.
- WPT **10,128/10,384**, only the 256 listed failures, no new failures.
- `make diff-trees`: four 1,500-page runs agree with corrected parse5.
- `make diff-xml` with lxml: 4,000 documents, zero differences; 3,000 round
  trips, zero losses.
- Declarations **5,930 graded/195 excluded**, style API **4,340/73**, rules
  **7,706/0**, computed **2,646/36**, collections **14,012/0**; every lane has
  zero disagreements, unanswered questions and refusals, exact empty ledgers.

The own isolated ASan/UBSan suite also passes (exit 0), with the same engine
and suite code:

```
make -j1 asan-suite SUITE=tests/suites/1373-scroll-into-view.cpp
one_suite: 1 suite(s) passed, each alone: scroll_into_view_aligns_ancestor_scrollports
```

Full sanitizer/deep/fuzz runs belong to the landing lot. This isolated pass
was before the current-main merge; post-merge validation is recorded below.

## Current-main integration refresh

Merged main `45ffc00a2bcd596d0b44ae2bb7769ff9098bf714` at `c89cdda52`.
The only code conflict was disjoint helpers: retain the new operation and
main's landed sticky geometry, rather than overwriting either. The target and
scrollport now use the same sticky/ancestor-sticky displacement as the existing
bounding-rectangle getter. This is integration with landed #1367, not a second
sticky implementation or a transformed-geometry repair.

A permanent independent integration page,
`tests/computed/1373-scroll-into-view-sticky.{html,js}`, asks a stuck target and
its child to align, including end and nearest. Chromium answers scrollTop
150, 150, 70, 150. The dedicated suite pins those four reference answers.
A saved executable built from the merged tree with **only this phase's engine
file restored from main** supplies the comparison; then restore the merged
file and rebuild. `tools/watch/try.sh` against that main executable reports:

```
1373-scroll-into-view: 570 lines; differ from the browser: main 434, with it 22; mended 412, LOST 0
1373-scroll-into-view-transform-control: 2 lines; differ from the browser: main 1, with it 2; mended 0, LOST 1
1373-scroll-into-view-sticky: 4 lines; differ from the browser: main 1, with it 0; mended 1, LOST 0
```

The transformed control deliberately exits 2 to expose the classified loss;
it has not been made green by changing its answers. Fresh `make -j2 all`,
the focused suite and `make -j2 test` pass: **1,224 engine suites and 114
cross-origin checks**, zero failures. Documentation and suite-shape checks
also pass with no floor, ledger or README suite-count changes.

The merged-tree own isolated ASan/UBSan refresh also **passes (exit 0)**:

```
make -j1 asan-suite SUITE=tests/suites/1373-scroll-into-view.cpp
one_suite: 1 suite(s) passed, each alone: scroll_into_view_aligns_ancestor_scrollports
```

The initial `-j2` rebuild exhausted the 3.9 GB sandbox while compiling
DomStyleBindings alongside DomHtmlBindings (cc1plus killed); no test had run.
Stopped that build and resumed with one compiler, which completed and passed.
No concurrent heavy work, sanitizer suppression or build-flag change was used.

## Cost

Measured alone at `cf7ef3374` against two runs of the saved `2fcd5e95` binary:

```
build/litebird --run-script tests/computed/1373-scroll-into-view-cost.js tests/computed/1373-scroll-into-view.html
```

Each row is **500 operations × three batches**, with `gc()` between batches;
elapsed milliseconds use Date.now. The moving row resets the port to zero
before each call. The repeated-alignment row leaves it aligned after the first
call. Both use `behavior:instant`.

| case | main A ms | main B ms | fixed ms | sum main → fixed |
| --- | --- | --- | --- | --- |
| bounding-rect width control | 22/7/6 | 6/5/6 | 12/6/8 | 15,000 → 15,000 |
| reset and scrollIntoView | 1/2/2 | 2/2/2 | 67/52/51 | 0 → 120,000 |
| repeated alignment | 1/1/1 | 1/1/1 | 48/46/42 | 0 → 120,000 |

These are new-work costs against a no-op, not an equal-work speed comparison.
Even an already aligned request now resolves styles, checks the ancestry and
computes alignment. The control also shows cold-run noise; there is no general
speed claim.

The same 500-operation × three-batch cost probe was repeated alone after
that merge against the saved current-main executable (two main runs):

| case | main A ms | main B ms | merged fixed ms | sum main → fixed |
| --- | --- | --- | --- | --- |
| bounding-rect width control | 6/6/6 | 6/5/6 | 7/6/6 | 15,000 → 15,000 |
| reset and scrollIntoView | 2/1/2 | 2/2/2 | 57/55/52 | 0 → 120,000 |
| repeated alignment | 1/2/1 | 1/1/2 | 67/53/51 | 0 → 120,000 |

Again this is added work, not an equal-work speedup claim.

## Still open

The [scrollIntoView follow-up](../tasks/1373-scroll-into-view-boundaries.md)
keeps the 22 transformed-target mismatches, smooth animation/interruption,
negative/logical scrolling ranges, scroll snap, cross-document frame traversal
and geometry-model limits explicit. None of the 22 main-fixture differences was newly lost; the separate two-line
control above does lose one answer and has the explicit existing-door ruling
above. The separate
painting/clipping and sticky claims are not implemented here. No README
suite-count change, exception list, floor or expected-debt edit.
