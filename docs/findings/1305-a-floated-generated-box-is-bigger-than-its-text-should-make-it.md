# A floated generated box is bigger than its text should make it

**Finding 1305.** Row 68's page was measured on 21 December on the merge of
`main` `2b9a8ac`, on the claim of
[task 972](../tasks/972-a-generated-box-is-always-an-inline-run.md), and the
whole table answered as Chromium 158.0.8127.0 answers it: the clearfix `40`
high, the block-level generated box `24`, `42`, `32` and `34` through its
heights and margins, `list-item` and `table` `24`, the `inline-block` `20`,
the flex container `12`, the absolutely positioned box placed at the right
edge, and the floated one painted on the line of the text it floats beside
(Phase [1305](../phases/1305-a-generated-box-is-laid-out-as-what-its-rule-says.md)
holds the two probes). Phases 990, 1129 and 1263 had carried the row, and
its "Still open" had stayed to name work that was done.

One thing on the same probes is wrong, and it is not anything the row
claimed. The row asks where the floated generated box goes, and the answer
is right; what is wrong is the size of the box itself. On the page of the
phase's suite, `getComputedStyle(el, '::before').width` and `.height` of

```css
.b1::before { content: "fl"; float: right }
```

answer `10.6719px` and `20px` here, where Chromium 158 answers `10.0781px`
and `19px` — the text `fl` is 5.9% wider than the browser measures it, and
its line is a pixel taller. The control on the same page is a real element
of the same text and the same float, and it answers the browser's numbers
exactly, here as there: `getBoundingClientRect` of the floated `div` is
`10.0781x19`, and on the page of the body's `font: 10px/12px monospace` the
floated `span` of the row's own font answers `12.0410x12` against the
browser's `12.0469x12`. So the fault is not the measurement of text in a
float, which is the browser's to a hair; it is the generated box that is
measured from something else than the text it carries — an earlier probe of
8 December had a real floated span at `19.266` against the browser's
`12.047`, and that number does not come back on either page here, so it
belonged to that probe page and not to the layout.

What it costs on the row's page: nothing the row asks. The float still goes
to the right edge of the line it is on and the text beside it is where the
browser puts it; only the float's own rectangle is a few tenths wide and a
pixel tall. The suite of the phase does not pin it, and this finding is its
record, with no row of its own: AGENTS.md stands at 79,921 of its 80,000
bytes on this watch, and the struck row's own "Done in" prose does not fit
beside a new one. Whoever trims the board next (as #1279 did) may give it a
row under 972's.

**Done in Phase 1575**
([phase](../phases/1575-a-generated-box-is-measured-in-the-face-it-is-laid-out-in.md)):
the fault was in the readout that answers a generated box's used size
(`generated_used_size`), in two places. It measured the text in the
computed `font-family`'s initial `"serif"` — the generic serif face —
where layout measures the same box in the default face (a declared
family already agreed on both doors; a 2×2 probe of family by script
tag puts the whole 5.9% on the family string). And it took
`line-height: normal` for a flat 1.25em where layout takes the face's
own line height (Phase 1198's measurement). The floated `::before` of
the page above reads `10.0781px × 19px` since; monospace's normal line
reads 11px at 10px, not 12.5px; suite 1305 pins the rectangle. The
generic serif face itself — wider than the default face on an explicit
`font-family: serif`, on layout's door too — is the
general-family-list row's ([task 656](../tasks/656-general-family-list-fallback.md)),
unchanged.
