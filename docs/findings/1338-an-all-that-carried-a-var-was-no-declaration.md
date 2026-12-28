# Finding 1338 — an `all` that carried a `var()` was no declaration

Phase 806 measured the row: an element the sheet styles and an inline
`all: initial` on top still read the sheet's `margin-top`, `colour` and
`display`, where both references read the reset — twenty answers, cause 3 of
the differential. Phase 893 taught the cascade the keyword expansion and the
read-back paths followed, and the twenty answers have agreed since. What the
row still held was one shape the expansion never reached: a value that
carries a `var()`.

The handler read a CSS-wide keyword out of the declaration's text —
`ascii_lower(trim(declaration.value))` checked against five words — and
`continue`d past anything else. `all: var(--kw)` was therefore no
declaration at all, in the object-model cascade that `getComputedStyle`
answers from: every property the `all` covered kept the value some earlier
declaration had given it. Measured on the row's first hour, Chromium
158.0.0's answer for the same pages, with the sheet's
`margin-top: 5px; color: #123456; display: flex` under every one:

- `style="--kw: initial; all: var(--kw)"` — `0px`, the body's colour,
  `inline` here kept `5px`, `rgb(18, 52, 86)`, `flex`;
- `all: var(--none, initial)` — the same three resets, for the fallback's
  sake, and kept the sheet's three;
- `--kw: 9px` — `margin-top: 9px`, the colour and the display unset, where
  nothing moved here;
- `--kw: red` — the colour `rgb(255, 0, 0)`, the rest unset, where nothing
  moved here.

The first two are CSS Variables 1 §3.1's invalid-at-computed-value-time law
— the guaranteed-invalid value `--x: initial` restores, and the fallback
answers where the name is not declared — and the last two are the same law
met from the other side: a substituted value is applied per property, and
where a property's grammar refuses it the property is invalid at
computed-value time, which is `unset`. Neither half can be answered where
the cascade *applies* the `all`: the sheet's declaration is applied before
the element's inline `--kw` is stored, and a substitution there reads the
guaranteed-invalid value for every inline-declared name. The law the
standard asks is answered at the read, and the read — `declared_value`,
which substitutes for every declaration it answers — already had all of it:
substitution, fallback, guaranteed-invalid, the per-property grammar, and
`unset` for what fails.

So the fix is the shape the standard's own wording takes: the declaration
is valid at parse time (a value that carries a `var()` is parsed, not
refused), the erasure happens where the `all` was written in source order,
and the raw text is what the block stores. `declared_in` hands the all
entry's text to every property it covers, the property's own grammar
answers it, and what fails computes as `unset`. One law, asked once, in the
place the cascade already keeps for it — no per-property machinery written
a second time.

The neighbours the row leaves are the ones it found: an inline
`all: revert-layer` rolls to the user-agent layer where Chromium rolls to
the author sheet's own declarations (row 73's table has this row for
`color`, and it did not move), and the cascade that paints answers a
var-carried `all` as if it were not there, as it has since Phase 893's
keyword law — the painted side of the same pages is the paint cascade's own
question. Numbers: six probe pages, thirty-one computed answers against
Chromium 158.0.8127.0, all agreeing; the fifteen of them pinned by the
phase's suite; the engine's 1,177 suites green.
