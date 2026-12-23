# Finding 1402 — the line took its height from the baseline

## What was asked

Row 113 (`docs/tasks/990-an-inline-boxs-rectangle-is-a-line-height-tall.md`)
ended with a clause it called "a row of its own": *a line box shorter than its
strut* — `line-height: 8px` at `font: 16px` was 9.54px in the engine and 8px in
Chromium, "because the line's height is taken from the strut's ascent and
descent rather than from its `line-height`".

## What the numbers said

The diagnosis was right about the symptom and wrong about the culprit. The
strut's ascent was already clamped to its own line-height (a Phase of its own,
for `line-height: 0`); what grew the line was the *text fragment's* baseline.
A `line-height` below the face's content area makes the half-leading negative,
so the box's baseline lands outside the box: for 16px monospace at
`line-height: 8px` the baseline is 9, and `finish_line`'s
`ascent = max(ascent, fragment_baseline(f))` handed the line that 9 as its
height.

The shape of the error confirms it. With `lh` from 0 to 24 the engine answered
`5 6 7 9 10 12 16 19 20 24` where Chromium answers `0 1 4 8 10 12 16 19 20 24`,
and the error vanishes exactly where the line-height reaches the face's content
area (19px on this sandbox) — for then the half-leading is no longer negative
and the baseline is inside its box again. Moving the font size at a fixed
`line-height: 8px` moves the error the same way: 8, 8, 9, 10 at 10px, 12px,
16px, 20px.

## What it cost

One clamped ascent in `finish_line`, kept beside the unclamped one: the height
takes each box's baseline clamped into the box, the line's reported `baseline`
keeps the true value so `vertical-align` and the painters are where they were.
Sixteen measurements now agree with Chromium 158.0.0 to the hundredth, including
the two-line block that was 18px tall and is 16, and every box after a short
line, which stood a pixel low.

## What it did not fix

A smaller font inside a short line: `<span style="font-size: 10px">x</span>` in
a `16px/8px` line is 9px here and 10px in Chromium — on the pre-change tree as
well, so a rule of its own. It is written down in
`docs/tasks/1402-a-line-box-is-as-tall-as-its-struts-line-height.md`.
