# Phase 1484: font on both context prototypes

## What was wrong

Each context carried its own `font` accessor from the renderer's
bridge, capturing its context, with none on either prototype. The
setter took an already-coerced value and handed it to the renderer's
string parser, which kept the raw text: it accepted forms Chromium
rejects (`50% 12px serif`, `12px serif,`, `12px serif !important`,
`0 12px serif`), rejected forms Chromium accepts (size keywords,
system fonts, `oblique <angle>`, scientific notation, `bold italic`
in any order), echoed assignments back unserialised, resolved
relative sizes against a fixed 16px, and capped the parsed size
internally at 1600px while echoing the raw string. No DOMString
conversion ran, so `@@toPrimitive`/`toString`/`valueOf` were never
called, a Symbol never threw, authored exceptions never happened,
and a bad or cross-interface receiver read or wrote the captured
context instead of throwing `Illegal invocation`. Phases 1359,
1401, 1424 and 1456 left "`font` semantics" open in so many words.

## What changed

Both context prototypes expose one shared receiver-checked `font`
accessor pair (`get font`, length 0; `set font`, length 1;
enumerable and configurable; no own `prototype`; neither is a
constructor); association erases the legacy own accessor. The brand
check comes first for both halves: a bad or cross-interface receiver
throws `Illegal invocation` before any conversion is attempted. The
setter converts its value as a DOMString (string hint) with this
property's prefix, `Failed to set the 'font' property on '<Iface>': `,
the operation realm's traced TypeError prototype, and retention of
the previous font on any failure — the conversion machinery Phase
1456 landed for `direction`, now shared.

The renderer's raw-string parser is replaced by a full CSS font
shorthand parse and serialise: components in any order, each once
(`normal` fills slots), `oblique <angle>` mapping exactly 14deg (any
unit) to italic and other angles in [−90°, 90°] to normal omitted,
weights 1–1000 with fractions truncated (700 serialises as `bold`),
size keywords, `larger`/`smaller` at ×1.2/÷1.2 exactly, absolute
units at the CSS constants, line-height validated then dropped, the
family rules (generics lowercased and unquoted when safe, custom
names keeping case, multi-word and unsafe names quoted and escaped),
system fonts mapping to `16px Arial`, sizes capped at 10000px and
serialised with `%g` (six significant digits, never an exponent).
Invalid values are ignored and retain the previous font. Relative
sizes resolve as Chromium does: a connected canvas against its
computed style (em and % from the element, rem from the root,
bolder/lighter from the parent weight), a detached HTML canvas
against 10px with rem from the document root, an offscreen context
at em = rem = 10px and %/`larger`/`smaller` against 0px. Reference
resolution is lazy by kind — only what a shorthand uses is resolved,
so a plain px assignment resolves nothing. One lifetime behaviour
differs from `direction`: once the owner frame's document is
discarded (the `CanvasCoordinateLifetime` death the coordinates
already honour), an HTML context's `font` reads the default
`10px sans-serif`, ignores sets, and still throws on Symbol
conversion, while other members keep working; the accessor checks
that lifetime after conversion, and the conversion itself still
runs. Native storage now holds the serialised form in the existing
`font` string field, saved and restored with state and reset to the
default by `reset()` and by canvas resize; the renderer's internal
parse feeds the same parser with 16px references and keeps its
1600px cap, so `measureText` and text rendering are unchanged.

## Verification

Main was `9ce18dcd4bd8fd46a37179556d865c72e818eca8` (its binary is the
comparison below); current main was merged in again before landing —
including Phase 1483's letter-spacing, which also touched
`Canvas2D.cpp` — and the fixture, suites and checker were re-run
exact after the merge. Save the base binary, then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1484-both-contexts-font.cpp
python3 -m pip install --target build/python Pillow lxml
PYTHONPATH=build/python python3 tests/canvas/check_1484.py --main MAIN_BINARY --candidate build/litebird
```

Chromium 158 vs main and candidate: **368 readings, 239 mended, 0
LOST and 0 wrong** — every descriptor, brand, conversion, message,
serialisation, reference, realm, storage and lifetime reading
matches. A separate navigation page checks saved and local setters
both take effect after frame removal on both interfaces, and still
throw on Symbol conversion there. The C++ suite tests the descriptor
and function shapes, brand checks with zero conversions attempted,
the conversion table against a retained sentinel, exact messages and
realms, authored exception identity, the serialisation battery
(keywords, system fonts, oblique angles, weights, families, escapes,
the 10000px cap), reference resolution for connected, detached and
offscreen owners, save/restore/`reset`/resize, prototype
shadowing/deletion/replacement with saved accessors still operating,
foreign-realm receivers, a removed frame, mid-conversion frame
removal, and GC.

Predecessors in the same trial: Phase 1456's 160-reading `direction`
page, Phase 1424's 164-reading `globalAlpha` page, Phase 1401's
78-reading `reset` page, Phase 1359's 153-reading `lineDashOffset`
page, Phase 1345's 270-reading `setLineDash` page and the path pages
are exact or unchanged with 0 LOST; the 1019 metrics page's answers
are identical to main (its 184 wrong readings against this Chromium
are pre-existing on main). The new font pixel page is exact against
Chromium (0 browser differences; 8860 pixels mended vs main), and
the historic pixel pages are pixel-identical to main apart from the
pre-existing 1359/1345/1318 browser differences (40/32/114 pixels,
unchanged from main).

## Cost

Run alone on one core, one warmup and 11 interleaved measurements:
`python3 tests/canvas/cost_1484.py --main MAIN_BINARY --candidate build/litebird`.
For 80000 assignment cycles across both interfaces (valid strings,
relative units, bolder/lighter, invalid strings, numbers, null,
`toString` and `@@toPrimitive` objects, and caught Symbol throws),
candidate measured main median 0.180780s, byte-identical main-copy
0.182412s (+0.90%), candidate 1.200607s (+564.12%). Median RSS was
38928 KiB for each; every checksum was 80000.

The headline is dominated by work main did not do: a full shorthand
parse and serialise per assignment, and — for relative units on
HTML canvases — a style resolve main never performed (its sizes
were fixed 16px). Reference resolution is lazy by kind, so plain px
assignments match main's cost; the residual is the `rem` root
resolve and the `em`/`%` element resolve. This is smaller than Phase
1456's +931.87% for `direction` and is not a claim of zero overhead.

## Still open

Relative units beyond em/rem/% (viewport units, `ch`/`ex`/`lh`) and
`calc()` sizes still parse differently from Chromium (probed during
this phase, outside the fixture's readings); `save`/`restore`
prototype placement and other context members remain open. The
[task](../tasks/the-canvas-interfaces-keep-their-members-on-the-object.md)
remains open.
