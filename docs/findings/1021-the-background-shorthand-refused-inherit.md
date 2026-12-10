# Finding 1021 — the `background` shorthand refused `inherit`

**Severity:** a child with `background: inherit` painted nothing from its
parent's background, and no error was reported.

**Measured before the change** (`--dump-paint`, the same page written with the
parent's values in the child): the `inherit` page had 8 commands, the explicit
page 9. The missing one was the child's own colour rectangle. An `initial`
control also differed.

**After the change:**

- Inline and sheet forms of `background: inherit` match the explicit page.
- The longhands `background-image`, `-position`, `-size`, `-repeat` and
  `-attachment` each match the explicit values with `inherit`.
- `make reftests`: 143 disagree, the same set as before the change. The ledger
  is unchanged. No reftest pair covers the shorthand.
- Suite 1021 holds those comparisons.

**Gap, measured and not fixed: inline `background-color: inherit`.** An inline
`background-color: inherit` paints nothing; the same declaration in a sheet
paints the colour. Fixing it by copying the parent's resolved colour made 17
`css-color/*currentcolor*` pairs disagree, because the parent's
`rgb(from currentColor …)` must resolve in the child. A correct fix needs the
cascade to keep the unresolved colour, which the engine does not store. The
shorthand's `inherit` copies the resolved colour, so it has the same limit for
a `currentcolor`-dependent parent colour.
