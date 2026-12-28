# Finding 943 — the svg had no factory, six methods, and no box

**Severity:** a page cannot build or carry a matrix, and measures nothing
inside an `<svg>`. Without `createSVGMatrix()`/`createSVGPoint()` the
pointer script the row is about — `p.matrixTransform(el.getScreenCTM()
.inverse())` — is a `TypeError` at its first call, six of the matrix's
eleven operations (`scaleNonUniform`, `flipX`, `flipY`, `skewX`, `skewY`,
`rotateFromVector`) are `TypeError`s too, `typeof DOMMatrix` is
`undefined` where SVG 2 §7.6 points pages at it, and `getBoundingClientRect`
of a `<rect>` or a nested `<svg>` answers `0 0 0 0` — a page laying out
against what a script measures (a tooltip on an SVG element, a hit region
over drawn content) gets nothing to lay out against.

**Found by:** the landing session's measurement of task 935's table
against Chromium 158 (`docs/tasks/935-an-svg-has-no-createsvgmatrix-or-
createsvgpoint.md` carries the whole table: two `undefined` factories, six
missing methods, `DOMMatrix` absent, two empty boxes — "Still open: all
of it"). Phase 920 had left exactly these open and said so in its
write-up.

**What changed:** `createSVGMatrix()` and `createSVGPoint()` landed on
SVGSVGElement (a `<rect>` throws, as Chromium's does), with `SVGPoint`'s
writable `x`/`y` and `matrixTransform` taking an `SVGMatrix` by brand and
answering a fresh point. The six methods landed beside the five of phase
920, one definition shared with `DOMMatrix` so each answers a fresh matrix
of the class it was called on; all post-multiply, and `rotateFromVector`
throws `InvalidAccessError` whenever either component is zero — measured:
`(0,1)`, `(1,0)`, `(0,0)` and a `1e-320` that the `float` conversion
zeroes, all four. `DOMMatrix` landed as the six-value matrix with `is2D`,
a constructor taking nothing, six numbers or row-major sixteen (the
sixteen answering not 2D), `fromMatrix` reading `a`..`f` with their
`m11`.. aliases, and the shared operations. `getBoundingClientRect` of
SVG geometry now answers the box of what is drawn — mapped to the page
through the root's place on it — for a `<rect>` its own geometry through
the full chain, for a nested `<svg>` the union of its children (an empty
one its viewport's origin with no size), the outermost `<svg>` keeping its
layout box (Phase 943).

**What this does not fix:**

- `DOMMatrix`'s 3D members (`m13`..) and the `…Self` variants and
  `fromFloat32Array`/`fromFloat64Array` are not here; the interface is
  the 2D half, recorded in the phase's "What is left" rather than
  guessed at.
- `DOMMatrix.multiply` takes the brand check `SVGMatrix.multiply` has,
  not the dictionary form the modern spec spells.
- `getClientRects()` of SVG geometry is still layout's answer (empty),
  where the browser returns the drawn box's rects.
- The row's nested-`<svg>` line `40 60 17 17` is what the content-union
  rule answers when the content fills the viewport (reproduced against
  the reference in the phase); on the row's own page — a rect at
  `(1,2,10,10)` — live Chromium 158 and this engine both answer
  `41 62 10 10`.

## The landing session's trial

Running the branch on the landing session's own page taught four things
the row's table did not carry:

- **A raw `args[i]` is a crash waiting for an empty call.**
  `multiply` read `args[0]` before any `require_args`, and `Args` is a
  `const std::vector&` — `args[0]` on an empty vector reads past the
  end, which the trial's heap layout turned into `exit 139` where
  Chromium throws `TypeError`. The rule for this engine: no index of
  `args` without `require_args` first, and the wrong-kind TypeError is
  the same message the browser names.
- **SVGMatrix members are finite; DOMMatrix's are not.** Chromium 158
  throws the TypeError for `m.a = 'x' | NaN | Infinity | undefined |
  {}` and accepts `'5' | null | true` on `SVGMatrix` and `SVGPoint`,
  but stores the NaN on `DOMMatrix` (unrestricted). One setter rule for
  both would have been wrong either way.
- **`getBBox` and `getBoundingClientRect` read `display` differently.**
  For the screen box, `display: none` anywhere empties it. For
  `getBBox`, `display: none` on the element itself or on an ancestor
  `<svg>` empties it, but a `<g>`'s own display never counts — a rect
  in a hidden `<g>` still measures — and a hidden child drops out of
  the parent's union.
- **`SVGGraphicsElement` is a smaller set than "the SVG tags with
  geometry".** Chromium 158 gives `defs` and `switch` a `getBBox`
  (their content) and withholds it from `clipPath`, `mask`, `pattern`,
  `marker`, `title`, `desc` and the gradients — the interface chain,
  not the tag's shape, decides.

## One place for a finite float

The third send-back added the rule the two earlier ones pointed at: an
argument becomes a finite float in exactly one function, or it throws.
The conversion is WebIDL's first — everything that converts (numeric
strings, `null`, `true`, arrays, a `valueOf`) still converts — and the
finite check is Chromium 158's after it. Two things worth keeping:

- **A `[&]` capture of a local helper is the same bug as capturing a
  `JsValue` in a `NativeFn`.** The methods are registered as
  `NativeFn`s that outlive the function that defines them; a reference
  to a closure on that function's stack is use-after-scope, and it
  showed up as a check that fired for some values and not others,
  differently on each run. Capture by value.
- **SVGMatrix and DOMMatrix differ on both sides of the rule.** The
  SVGMatrix methods and members throw the TypeError for a non-finite
  value; DOMMatrix's members and methods store the NaN. One shared
  helper with the interface's flag, not one behaviour for both.

## The fourth send-back: the check after the narrowing

The third send-back put the check in one place; the fourth measured
where the browser makes it. An argument becomes a **float** before it is
used, and the finite test is on that float: `1e39` — finite as a double,
gone as a float — throws in `translate`, `scale`, `scaleNonUniform`,
`rotate`, `rotateFromVector`, `skewX` and `skewY`, and in `p.x` and
`p.y`, while `3e38` and `1e-50` still pass. A matrix's own members are
**doubles** in the browser (`m.a = 1/3` reads `0.3333333333333333`,
`m.a = 1e39` reads `1e+39`), so they keep the double check for the
throw side and keep the recorded float storage for the value side; a
DOMMatrix's members stay free. The float goes first, then the finite
test — never the other way round, or `1e39` slips through to an
`Infinity` the browser never had.

## The fifth send-back: test before you narrow

Narrowing first is one rounding too early. A double just above the
largest float (`3.4028235e38`) rounds down to that float, so a check on
the float waved it through while Chromium 158 threw; the browser's test
is on the double — `!(fabs(number) <= FLT_MAX)`, false for NaN too —
and the cast comes after. The largest float itself still passes, the
midpoint and everything above still throw (they did, by way of
`Infinity`), and the conversion order falls out for free: the first
argument throws before the second is ever converted. WebIDL's letter
rounds first and would keep the sliver; the repository counts by the
browser, and the mend holds whichever word wins, because `main` throws
for these values today.

