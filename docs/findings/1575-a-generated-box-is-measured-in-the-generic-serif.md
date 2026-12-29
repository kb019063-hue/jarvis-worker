# Finding 1575 — a generated box is measured in the generic serif, not in the face it is laid out in

**Severity:** conformance. Any generated box whose used size
`getComputedStyle` answers reads a pixel taller than the browser's
whenever its `line-height` is `normal` (every face: 20px for 19px at
16px); and wherever no `font-family` is declared anywhere — the
default face — its width is the generic serif face's, 10.6719px
against Chromium 158's and this engine's own real float's 10.0781px
for the same text.

The fault is finding 1305's, found by measuring its page again on the
claim base (`fe1c678`): the floated `::before` of
`.b1::before { content: "fl"; float: right }` read `10.6719px × 20px`
where Chromium 158 and a real floated `div` of the same text read
`10.0781px × 19px`, and measuring the declared families showed the
height wrong on every one (monospace 10px: 12.5px for 11px;
sans-serif 10px: 12.5px for 11px) while their widths already agreed
with layout to the fourth decimal. The readout that answers a
generated box's used size, `generated_used_size`
(`src/js/DomStyleBindings.cpp`), re-measures the box's text from
computed strings in a `GeneratedFont` of its own building, and two of
that setup's answers were not layout's: with nothing declaring a
family, the computed `font-family` is the initial `"serif"` — the
generic serif face — where layout's style for the same box carries no
family and measures in the default face (a 2×2 probe, family by
script tag, puts the whole width difference on the family string);
and `line-height: normal` fell through to a flat `font.size * 1.25`
where layout takes the face's own line height
(`ComputedStyle::effective_line_height` →
`FontRenderer::normal_line_height`, Phase 1198). A stated number or
length was already right.

Phase 1575 mends the readout's font setup only: the computed family
string stands unless nothing declares a family from the pseudo's
block through the element and its ancestors (longhand, `font`
shorthand or `all`, author or user-agent layer; `initial` stops the
walk as none declared), and `normal` becomes the face's own line
height. Evidence: suite 1305 pins the rectangle on five cases (red on
the base by the probe table in the phase doc, green here);
`getComputedStyle(host, '::before')` against real floated controls
agrees on the default face, explicit serif, monospace, sans-serif,
`<code>`, inherited/shorthand/stylesheet families and the
`initial`/`inherit`/`unset`/`revert` branches; `make test` 1340
engine suites + 114 cross-origin checks. Finding 1305's remainder is
closed; the generic serif face being a different face from the
default here (explicit `serif` wide on layout's door too) stays with
the general-family-list row
([task 656](../tasks/656-general-family-list-fallback.md)).
