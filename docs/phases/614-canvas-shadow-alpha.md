# Phase 614: a shadow has the alpha of what cast it

The canvas shadow capture tracked geometric coverage separately from the
captured pixel. It used the coverage alone to paint shadows, ignoring the
paint's alpha: even a fully transparent gradient produced an opaque shadow.
The capture also multiplied `globalAlpha` into the source, then replay applied
it a second time to the source. An active filter discarded the source alpha
and replaced it with coverage. A zero-blur, zero-offset shadow was painted
under the source even though Canvas specifies no shadow in that case.

The shadow now uses the captured pixel alpha (paint alpha × coverage × global
alpha), and replay temporarily uses unit global alpha. Filter input retains
the captured alpha. An unblurred shadow at zero offset is skipped. The context's
own `globalAlpha` is restored after replay. This does not change the shape's
coverage gate or compositing operator.

The standalone suite tests both HTML and Offscreen canvases: transparent and
half-alpha gradient fills, half global alpha alone and in combination, shadow
colour alpha, image alpha, a filter, no self-shadow, text glyph shadows, and
`putImageData` bypassing shadow, alpha, filter, clipping and transform. The
pre-fix suite failed on an opaque shadow from a transparent gradient. A separate
28-case `tools/conformance/verify_canvas_shadow_alpha.py` compares both canvas
paths against Skia via `@napi-rs/canvas`; all 28 alpha results agree. Skia is an
independent implementation, not a browser. Text glyph rasterization and blur
are not compared by this oracle.

Still open: the capture is clipped to canvas bounds and to the current clip
*before* the shadow is offset. A shape just outside the canvas or outside a clip
therefore fails to cast a shadow back inside: with a 10px offset, Litebird
answers alpha 0 where Skia answers 255 for each. Clip coverage can also be
applied twice. This work does not claim those cases or a general Canvas filter
and shadow compositing audit. The buffers remain canvas-sized. Local full
`make asan` and `make deep` are reserved for CI per the active watch.

Local checks: unit suites 638/638; HTML tree construction 1973/1973;
JavaScript 1153/1158; DOM 678/678; URL 1188/1188; XML 1718/1718; WPT
9570/9824 with no unexpected failures; tree and XML differentials passed;
render reftests 71/72 plus one known failure and 41/41, and Canvas data URL
45016/45016. One earlier full unit run, concurrent with the sanitizer build,
failed the unrelated `websocket_permessage_deflate_rfc7692` network assertion;
it passed alone and the complete suite passed on immediate rerun.
Four isolated mutations, reverting respectively source-alpha shadowing, unit
global alpha on replay, zero-offset suppression, and filter input alpha, each
made the new suite fail; the restored implementation passes again.
The new suite also passed alone under ASan+UBSan (serial sanitizer build,
unit harness at `-O0 -g1`). `make fuzz` passed, including sanitizer-backed
page fuzzing. Full sanitizer and deep jobs remain the landing lot's CI gate.
After the watch ended, `main` was merged locally: all 644 unit suites, the
focused `asan-suite`, fuzz, both differentials, the conformance corpora and
WPT passed again on the combined tree; the Skia oracle remained 28/28.
After a second `main` merge, the same checks passed again: 645/645 unit
suites, focused `asan-suite`, fuzz, all listed corpora and both differentials,
and 28/28 Skia alpha probes.
