# Finding 1753 — a percentage was the only position a stop could have

Status: **open**. Phase 1753
(`docs/phases/1753-the-stop-grammar-a-percentage-was-the-only-position-of.md`)
measured it, wrote it down, and pinned the percentages it does read
(`tests/suites/1753-a-gradients-percentage-stops-paint-across-the-box.cpp`);
the fix is left to a phase that can touch
`src/css/StyleResolver.cpp`, which five open pull requests named on 27 December
2026. The row is
[task 1753](../../docs/tasks/1753-a-gradient-stop-in-lengths-paints-nothing.md).

## What it is

`parse_gradient_stop` takes a stop's position from the second token only when
that token ends in `%`:

    if (toks.size() == 2) {
        std::string_view pos_tok = toks[1];
        if (pos_tok.empty() || pos_tok.back() != '%') return false;

`parse_linear_gradient`, `parse_radial_gradient` and `parse_conic_gradient` each
answer `false` for the whole declaration when a stop fails, so the browser
drops the layer: `background: linear-gradient(to right, red 0px, blue 40%)` is
a box of no background at all, where Chromium 158 paints the ramp. The token
count rejects CSS Images 4 §3.5.2's two-position stop one line earlier
(`toks.size() > 2`).

## Why it had not been seen

Every host in the suites that paint a gradient pins its stops in percentages —
`rgb(255,0,0) 50%, rgb(0,0,255) 50%`, the strip of phase 1153, the ramp of
phase 1106 — and on those the grammar is right. The form that fails is the one
a stylesheet writes when the same design has a fixed width: `red 0 40px`. The
family's own remainder said "`repeating-linear-gradient` rasterizes no gradient
pixels anywhere", which is not what `main` does (a repeating gradient of
percentage stops paints its stripes); that sentence was the only trace of this
and it named the wrong axis of the fault.

## The row it was found in, and the row's own staleness

The sentence was in
[task 1106](../../docs/tasks/1106-an-inline-boxs-background-colour-is-painted-over-its-line-box.md),
whose file this pull request may not change (`check_pr.py`: "a pull request
changes the file of its own task"). Its leading table is stale as well, and
measured again on 27 December 2026 it is not the state of `main`: four hosts of
a span's `background: rgb(0,128,0)` in `font: 16px monospace`, one line-height
each, read at x5 off the rendered PNG, put the colour on **19 rows in every
cell at Chromium's own offsets** — 16px: rows 38 to 56 with the content top at
40; 20px: 96 to 114, top 96; 30px: 161 to 179, top 156; 40px: 236 to 254, top
226 — where the table says 16, 20, 30 and 40 rows. Phase 1153 fixed it and the
table outlived the fix by two weeks. Both corrections belong in that file, and
neither is in this pull request.

## What it costs

A dropped declaration is silent: no console line, no fallback colour — the
box's own `background-color`, if any, stays. So a page loses its whole
background to one `<length>` in one stop, and `getComputedStyle(el).backgroundImage`
answers the empty string, which is what a probe would have to test to see it
before a pixel is drawn.

Measured on `main` (`940193124`), 27 December 2026, 80x16 hosts at 800x600,
five x positions per host; the table of all seven hosts is in the phase.
