# Phase 1665: shadow members on both context prototypes

## What was wrong

The native shadow state existed — `shadow_blur`, `shadow_color`,
`shadow_offset_x/y` on the context, saved/restored with the state
stack, cleared by `reset()` and resize, and painted from — but
neither context prototype exposed `shadowColor`, `shadowBlur`,
`shadowOffsetX` or `shadowOffsetY` to JavaScript. What pages
actually reached were captured-owner own accessors installed by
the legacy renderer bridge (`src/render/Canvas2D.cpp`), and their
semantics diverged from Chromium 158 on every axis measured:
the colour serialised as `rgba(0,0,0,0.000000)` (no spaces, the
raw alpha byte printed to six places) where Chromium prints
`rgba(0, 0, 0, 0)`; an unparseable colour — a number, `null`, a
boolean, a plain object — reset the colour to black instead of
retaining the previous one; `shadowBlur` accepted negatives,
`NaN` and infinities; the offsets accepted `NaN` and infinities
(`1e308` read back as Infinity); and nothing narrowed through
float, so `0.1` read back `0.1` where Chromium's float storage
answers `0.10000000149011612`. The members were also own
properties of each context object, so prototype wrappers and
descriptor probes found nothing.

## What changed

`setup_canvas_2d_context` (the shared HTML/offscreen setup in
`src/js/DomHtmlBindings.cpp`) now installs the four members as
shared prototype accessors on both interfaces, in the same shape
as `globalAlpha` (Phase 1424): enumerable, configurable, setter
arity 1, brand-checked before any conversion with the
operation realm's `TypeError` (`Illegal invocation`), and the
per-property `Failed to set the '<name>' property on
'<Interface>': ` prefix on conversion failures.

- `shadowColor` converts as a DOMString (string hint) and parses
  as a CSS colour (`Color::try_parse`, with `currentColor`
  resolving to black, as Chromium's initial value does).
  Unparseable values — invalid strings, numbers, `null`,
  booleans, plain objects — are ignored and the previous colour
  retained, silently. A `Symbol` throws, a throwing `toString`
  propagates, exactly as Chromium. Serialisation is Chromium's:
  `#rrggbb` when fully opaque, otherwise
  `rgba(r, g, b, a)` with spaces after the commas and the alpha
  as the shortest decimal that round-trips to the stored byte
  (`0x88` prints `0.533`, `0.25` prints `0.25`, `0` prints `0`),
  via the new `shadow_colour_string` helper.
- `shadowBlur`, `shadowOffsetX` and `shadowOffsetY` convert as
  unrestricted doubles (number hint). A non-finite result
  (`NaN`, `±Infinity`, `'abc'`, `undefined`) retains the previous
  value; blur additionally retains on any negative. Accepted
  values clamp to `±FLT_MAX` and narrow through `float`, as
  Blink stores them: `0.1` reads back `0.10000000149011612`,
  `16777217` reads back `16777216`, `1e-300` underflows to `0`,
  `-0` reads `0`, and a finite `1e308` saturates to
  `3.4028234663852886e+38` rather than overflowing to infinity.
  `Symbol` and `BigInt` throw `TypeError`s with the property
  prefix, as Chromium.

`associate_canvas_2d` now erases the four legacy own accessors
on DOM contexts — the same list that already carried
`fillStyle`/`strokeStyle`/`lineWidth`/`globalCompositeOperation`
— so DOM pages reach the prototype accessors; the standalone
renderer bridge keeps its accessors for non-DOM contexts,
unchanged. A discarded HTML document resets the four shadow
fields at discard (in `discard_canvas_document`, beside the
image-smoothing fields of Phase 1602); the accessors carry no
document-lifetime rejection, so conversions still throw where
Chromium throws and later setters still apply there. Offscreen
contexts are unaffected. Native storage, `save`/`restore`,
`reset`, resize and shadow painting are unchanged.

## Verification

Main was `21b231cea15754c818f1667956c744cd28fee20e`. Save its
binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1665-both-contexts-shadow-members.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1665.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **114 readings, 73 mended, 0
LOST and 0 wrong** — the colour parse/serialise tables (named,
hex, legacy and modern `rgb()`/`hsl()`, clamped and percentage
components, `currentColor`, `transparent`), the retain tables
(invalid strings, numbers, `null`, booleans, plain objects),
blur/offset filtering with float narrowing and `±FLT_MAX`
saturation, `Symbol`/`BigInt` `TypeError`s and their per-interface
messages, throwing `toString`/`valueOf` propagation,
`Symbol.toPrimitive` hints (string for the colour, number for
the lengths), brand checks in both directions, descriptors,
absence of own shadow properties on instances, saved accessors
applied across realms, `save`/`restore`/`reset`/resize, and the
frame-removal discard sequence for both interfaces all match.
A separate navigation page pins the discarded-document
behaviour: HTML shadow fields reset at discard and later
setters apply; offscreen retains them. The C++ suite covers the
value tables with retained sentinels, brand and descriptor
checks, cross-realm saved-accessor use, save/restore/reset/
resize, and both discard sequences.

Predecessors in the same trial (Phases 1607, 1526, 1456, 1424,
1401, 1359, 1345 and the older canvas pages) are exact or
unchanged with 0 LOST, including the 368-reading Phase 1484 font
page; the 1019 metrics page's answers are identical to main (its
184 wrong readings against this Chromium are pre-existing on
main). The new shadow pixel page is exact against Chromium (0
browser differences, 0 pixels changed vs main) and the historic
pixel pages are pixel-identical to main apart from the
pre-existing 1359/1345/1318 browser differences (40/32/114
pixels, unchanged from main). The pixel page uses unblurred
offset shadows only: the native shadow *blur* rasterisation
already diverges from Chromium on main (an exploratory blurred
probe differed by 1619–2015 pixels per band, identically on
main), which is the painter's, not this slice's. Suite 941's
default-colour expectation was updated from main's
`rgba(0,0,0,0…` serialisation to Chromium's `rgba(0, 0, 0, 0…)`.
The full test suite passes: all 1414 suites, run as four
sequential shard processes (354/353/354/353; a single-process
run in this sandbox flakes on worker-reply waits far into the
run, as in Phase 1607), plus the 114-check cross-origin suite.
The 1665 suite also passes under AddressSanitizer — the sandbox
cannot compile the whole sanitizer test binary, so it was
linked from the sanitizer objects behind a one-suite harness
with the same preamble, as in Phase 1607.

## Cost

Run alone on one core, one warmup and 11 interleaved
measurements: `python3 tests/canvas/cost_1665.py --main
MAIN_BINARY --candidate build/litebird`. For 6000 cycles of four
shadow assignments (colour parse included) and a `fillRect` on a
connected canvas, candidate measured main median 2.855979408s,
byte-identical main-copy 2.860439156s (+0.16%), candidate
2.885755433s (+1.04%). Median RSS was 41096 KiB for each. The
checksums differ by construction: candidate 696000 vs main
708000, exactly 6000 × the 2 characters Chromium's spaced,
trimmed serialisation saves over main's `rgba(255,0,0,0.500000)`
in the accumulator's `shadowColor.length` term.

The increase is the prototype dispatch and conversions main's
own accessors also paid (string conversion and colour parse per
assignment); it buys Chromium's filtering, retention and
serialisation. This is not a claim of zero overhead.

## Still open

- Blurred shadow painting: the native Gaussian blur diverges
  from Chromium's rasteriser (pre-existing on main; the
  `557`/`677` shadow lanes are unaffected either way).
  Unblurred offset shadows are pixel-exact.
- The paint-style accessors (`fillStyle`, `strokeStyle`, …) and
  the remaining context members are still own/captured legacy
  accessors; `letterSpacing`/`wordSpacing`/`fontKerning`/
  `textRendering` are still absent on both sides.

The [task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
