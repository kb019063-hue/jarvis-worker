# Finding 1108: the pattern factory was only on HTML instances

## Async-image follow-up

Lander's subsequent asynchronous 454-reading pla page found two LOST from
images owned by `createHTMLDocument`. Main was correct there accidentally:
empty/null repetitions masked its loading of bytes from a no-Window document.
The factory now treats such images as unusable after conversion and before
repetition validation/null, without changing drawImage or loading. It uses the
owner's has-window flag, not a live-realm test that would discard a previously
loaded frame image. Preserved asynchronous page and exact red/green harness:
`tests/canvas/check_1108_async.py`. Returned **267 mended/2 LOST** becomes
**273 mended/0 LOST**; all earlier pat/namespace/factory/PNG results hold.
Native regression genuinely fails before the fix and passes after it.

## Landing return and repair

Lander's wider 1985-answer pat page returned `a0f4d8d` with 38 LOST: eight
unloaded SVG-image nulls and thirty foreign-namespace img/canvas rejections
through the offscreen factory. The original clean probe was not enough.
Repair `e44992ec` checks native namespace and local name, admitting genuine
SVG image elements as unusable sources and rejecting foreign lookalikes before
repetition conversion. It adds no SVG-image decoder or raster change.

The supplied generator is preserved verbatim. On current main `d6b9722`, the
returned binding reproduces **1985 / 1147 mended / 38 LOST** exactly; repair
is **1985 / 1199 mended / zero LOST**. A new 721-answer namespace probe is all
equal (375 mended, zero LOST), and the expanded native test fails before and
passes after the fix. All 576 paint answers are unchanged from the returned
binding. The own 110-answer and actual-PNG probes still have zero LOST.
Use `tests/canvas/check_1108_return.py` for both wider pages. Full evidence,
remaining 292 pat differences and fresh main/copy/repair costs are in the phase.
The earlier measurements below are explicitly historical.

A product interface is insufficient when the producer is absent. CanvasPattern
was branded after Phase 1068, but an offscreen worker could not make one:
`OffscreenCanvasRenderingContext2D.prototype.createPattern` and the instance
member were undefined. HTML contexts had a separate captured closure per
instance, not the prototype method libraries wrap. Offscreen canvases could
not be used as sources in that HTML-only factory either.

There was also an incorrect older expectation, not just missing exposure.
The Phase 280 suite required null for invalid repetitions and non-sources.
Chromium 158 instead throws SyntaxError and TypeError, and accepts empty and
null repetitions as repeat. Explicit undefined spells "undefined" and throws
SyntaxError; omitting the required argument throws TypeError. Conversion is
observable even for an unloaded image, zero-size canvas or detached bitmap,
but a non-source must fail before an authored repetition conversion runs.

Phase 1108 moves this one factory onto both branded context prototypes and
adds the offscreen source route in the binding alone. It reads usability
after authored conversion, so a conversion that resizes the source to zero or
closes its bitmap cannot smuggle stale pixels into the snapshot. Blank canvas
sources do not acquire a context-kind lock. The native snapshot and existing
pattern interface/clone refusal remain intact. The own suite also demonstrates
that retaining the shared method does not retain a discarded context.

Reproduce the browser trial and actual painted-PNG check with:

```sh
python3 tests/canvas/check_1108.py --main MAIN_BINARY --candidate build/litebird
make -j2 suite SUITE=tests/suites/1108-both-contexts-make-patterns.cpp
```

On source `3e80cb6` plus fixture `e96ff51`, against main `57654dcc`, the browser
trial is **110 answers, 76 mended, zero LOST**; candidate matches all answers.
The actual screenshot is **480000/480000 pixels correct**, **2048 mended,
zero LOST**; existing colour/HTML-pattern control bands are unchanged.
Full local acceptance and the measured **0.160 microseconds per creation**
cost (not hidden as noise) are in
[Phase 1108](../phases/1108-both-contexts-make-patterns.md).

This is only the factory slice. Other context members still live on instances;
unsupported video/loaded SVG-image sources, pattern-taint consumption and general sampling/state
semantics remain in the parent task. No renderer, language or clone-walk change
is made, and the task is not closed.
