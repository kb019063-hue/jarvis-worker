# Finding 1428: SVG text spacing did not follow the document cascade

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
recorded a stylesheet `text { font-size: 40px; letter-spacing: 40px }` that
painted at 16px without spacing. Phase 1366 fixed the font size; SVG text still
read spacing only from the element's presentation attributes and inline style.
A stylesheet declaration could not reach a `<tspan>` or a referenced text;
normal inline also beat a stylesheet `!important`. The SVG text box could not
agree with the painter's document cascade because it did not build that cascade.

[Phase 1428](../phases/1428-svg-text-spacing-follows-the-document-cascade.md)
adds separate spacing probes to the existing render-local cascade. It filters
invalid values, preserves inline/stylesheet importance and layer order, rolls
back `revert-layer` to the next layer or presentation hint, keeps dotted
nested layers under their parent and anonymous layers distinct across sheets,
uses presentation hints only below the author cascade (including SVG's `calc(0)`
zero hint), resolves relative values at the element's own font size, and inherits the absolute result. The box and
painter share that cascade, including through `<use>` instances. The script-facing computed style also sees SVG
hints and rollback precedence. A horizontal `textPath`'s zero-degree glyphs now
use the ordinary box, so their final gap is counted just once.

Verification: `make -j2 suite SUITE=tests/suites/1428-svg-text-spacing-follows-the-document-cascade.cpp`
passed one suite, each alone. Chromium 158.0.0 and the branch agreed on all 27
trial lines; main differed on 17, with 17 mended and 0 lost. Separate nested
and use trials agreed on 10 and 7 lines respectively, with no losses. The
trials check box deltas and computed stylesheet values, including precedence,
layers, variables, inheritance, `textPath` and `<use>`.

Other SVG presentation properties (`fill`, `stroke`, `opacity`, and so on)
remain open; `getComputedTextLength()` is not implemented here.
