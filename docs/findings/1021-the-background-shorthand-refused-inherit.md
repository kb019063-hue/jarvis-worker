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

**The flat tree (measured on the mend, after Lander's trial on `1228cad`).** A
summary of `details`, its content, and a light child of a shadow host are
assigned to a `<slot>`, which is their parent for inheritance. A slot has no
background, so the browser gives the child the initial values. The first
version of this change read the document's parent there and painted the
host's background: 8 of 154 cases in the trial were lost that way.

The resolver now knows the flat-tree parent is a slot for an element whose
parent has a shadow root, or whose parent is `details`
(`inherits_from_a_slot`, `m_inherit_parent_is_slot`). The background
longhands and the shorthand take the parent through `background_inherit_parent()`,
which is nothing for such an element, so `inherit` keeps the initial value.
Measured with `--dump-paint`: `details` with `background: inherit` on its
summary, and a light child of a shadow host with a `<slot>`, each paint exactly
what the same element paints with `background: initial`. The shadow case was
checked with the page's script, not in the suite (the suite's helper runs no
script); the `details` case is in the suite.

**Flat tree, one step wider (Lander's note 7613144148).** The children of a
`display: contents` element, the fallback content of a `<slot>`, and the children
of `marquee` and `object` were also wrong: they took an ancestor's background where
the browser gives `none`. Each is now taken from its flat-tree parent (see Phase 1021).
Measured here against the same page with `background: none` on the child, for six
cases: all equal. The browser's own numbers are in Lander's trial, not reproduced in
this sandbox.

**Not done.** A slot that a rule gives a background, and the other items Lander
lists as open (a `display: contents` parent that inherits, `<slot style="display: block">`
with a background): these are not covered by this change.
