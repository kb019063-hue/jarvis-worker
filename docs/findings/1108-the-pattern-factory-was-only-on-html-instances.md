# Finding 1108: the pattern factory was only on HTML instances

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
unsupported source kinds, pattern-taint consumption and general sampling/state
semantics remain in the parent task. No renderer, language or clone-walk change
is made, and the task is not closed.
