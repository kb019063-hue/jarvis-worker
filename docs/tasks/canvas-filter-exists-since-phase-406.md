# Canvas `filter` exists since Phase 406

**Canvas `filter` exists since Phase 406** ([`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [finding 406](docs/findings/406-no-way-to-ask-for-a-filter.md)): `typeof ctx.filter` was **`undefined`**, so none of §4.12.5.1's ten filter functions could be asked for — while `ImageFilter` had six of them implemented in `src/render/ImageFilter.cpp` and nothing reaching it. One live accessor starting at `"none"`, a **whole-value** parser (an unknown function, a bad number, an unbalanced parenthesis or a `blur()` with no unit all leave the **previous** filter in place), the two missing matrices (`hue-rotate`, `saturate`) on one shared `apply_color_matrix`, and filtering done on the **captured buffer** rather than per pixel — a filter is a property of the drawing, not of a pixel, and `blur`/`drop-shadow` need their neighbours.

**`replay_captured`'s coverage gate is right for a shadow and wrong for a filter:** a blur's softened edge and a drop shadow's silhouette are all at zero coverage, so the gate silently drew an *unfiltered* shape and every "is the shape the filtered colour" assertion passed.

**`blur(2)` is invalid CSS** (`<length>` needs a unit; `blur(2px)` parses), and `drop-shadow`'s colour may come first or last with the blur optional.

**Phase 535** replaces the box approximation in `ImageFilter::blur` with a normalized separable Gaussian (CSS length as σ, premultiplied alpha, transparent beyond the bitmap); filter `drop-shadow()` shares it. The 3σ support and σ cap at the largest bitmap dimension bound the work.

**Phase 571** gives the value an environment, taken when the setter runs: the canvas element's computed `color` and font sizes through its document's stylesheets, falling back to the initial black and 16px when the element is not connected or there is no element. Drop-shadow's unstated colour is that `currentcolor` — the CSSWG's resolution of issue 2766, which §4.12.5.1.1 maps to the element colour at the time the colour is specified — and so is the `currentcolor` keyword itself; the colour is read by the full CSS `<color>` grammar via `Color::try_parse` (`rebeccapurple`, `hsl()`, `rgba()`, `transparent`, colour-first order), and `FilterFunction::color_is_currentcolor` records the resolution while save/restore carries the colour that went in. Lengths take `em`/`ex` against the element's font size, `rem` against the root's, and the absolute units `pt`/`pc`/`in`/`cm`/`mm`/`q`; percentages still have nothing to resolve against and stay invalid.

**Phase 843** adds a deliberately bounded local `url(#id)` subset. The reference resolves only against the connected canvas owner's document, and currently compiles one connected SVG `<filter>` containing exactly one SVG `<feGaussianBlur stdDeviation="N">` into the existing Gaussian blur pipeline. IDs stay case-sensitive. External/quoted/escaped URLs, unresolved IDs, the wrong namespace, filter attributes or primitive inputs the subset cannot interpret, and every other primitive or chain are rejected as whole assignments; the previous filter remains in place. The existing filter-function grammar, capture and replay path are unchanged.

**Still open:** broader SVG filter primitives and chains, including `feOffset`, are unsupported. The Phase 406 50px radius cap was widened to the largest bitmap dimension, which remains the σ cap.

## Files

`src/render/Canvas2D.cpp`, `src/render/ImageFilter.cpp`, `tests/suites/406-canvas-filter.cpp`, `tests/suites/535-canvas-filter-gaussian-blur.cpp`, `tests/suites/571-the-shadow-colour-is-the-element-colour.cpp`, `tests/suites/571-currentcolor-is-the-colour-at-set-time.cpp`, `tests/suites/571-filter-lengths-take-em-ex-rem-pt.cpp`, `tests/suites/571-drop-shadow-reads-the-css-color-grammar.cpp`, `tests/suites/571-filter-ignores-what-it-still-cannot-parse.cpp`, `tests/suites/571-filter-colour-survives-save-and-restore.cpp`, `tests/suites/843-canvas-filter-url-reference.cpp`, `docs/phases/843-canvas-filter-url-references.md`, `docs/findings/843-canvas-filter-url-references.md`

## Described in

[`docs/phases/406-canvas-filter.md`](docs/phases/406-canvas-filter.md), [`docs/findings/406-no-way-to-ask-for-a-filter.md`](docs/findings/406-no-way-to-ask-for-a-filter.md), [`docs/phases/535-canvas-filter-gaussian-blur.md`](docs/phases/535-canvas-filter-gaussian-blur.md), [`docs/findings/535-box-blur-was-not-gaussian.md`](docs/findings/535-box-blur-was-not-gaussian.md), [`docs/phases/843-canvas-filter-url-references.md`](docs/phases/843-canvas-filter-url-references.md), [`docs/findings/843-canvas-filter-url-references.md`](docs/findings/843-canvas-filter-url-references.md); HTML §4.12.5.1

## Note

`fast_opaque` is gated on `m_capture_depth == 0`, so a filter bypasses it for free — but suite **391** aborts on that injection before this suite runs, so prove a fast-path catch by asking the canvas, not by the runner's exit status. `grayscale(0.5)` leaves the channels **unequal** (`155,27,27`, not `154,154,154`); the sigma=1 impulse in suite 535 is held to α 41 at centre, 25 axial and 15 diagonal; that suite also holds `drop_shadow` to the Gaussian weights without changing its source, and the 10×8 source in suite 406 answers 239 at its interior pixel under sigma=2
