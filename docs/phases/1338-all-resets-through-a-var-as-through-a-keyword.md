# `all` resets through a `var()` as through a keyword

**Phase 1338** closes row 26 (task 806): `all` covers every property it
covers — everything but `direction`, `unicode-bidi` and the custom
properties — through a `var()` as through a keyword. Phase 893 taught the
cascade the keyword expansion, and the keyword answers have agreed with the
two references since; what the row still held was the value that carries a
`var()`: the object-model cascade (`compute_block`,
`src/js/DomStyleBindings.cpp`) read a CSS-wide keyword out of the
declaration's text and dropped anything else, so `all: var(--kw)` was no
declaration at all — the sheet's `margin-top`, `colour` and `display` stood
exactly as if the `all` had never been written, where jsdom 31.0.0's
cssstyle and Chromium 158.0.0 answered the reset.

The law the declaration follows now is CSS Variables 1's own, which the
cascade already asked of every other declaration: a value that carries a
`var()` is **valid at parse time** — so the erasure happens where the `all`
was written, in source order, wiping everything it covers — and the value
each property takes is answered **at the read**, where the whole cascade,
an inline `--kw` written after the sheet's `all` among them, is in place
(`declared_value` substitutes per property). What the read answers, per
property (§3.1):

- a substituted CSS-wide keyword answers as that keyword, through the same
  `kind_of` the Phase 893 keywords answer through;
- a substituted value the property's grammar takes, the property has:
  `--w: 9px` gives `margin-top: 9px` while the colour and the display,
  which refuse `9px`, are invalid at computed-value time;
- a value the grammar refuses, and a `var()` that cannot be substituted at
  all — a name no declaration gives, the guaranteed-invalid value
  `--x: initial` restores, an empty `--x: `, a cycle — is invalid at
  computed-value time, which is `unset`: inherited properties take the
  parent's, the rest their initial value;
- a **literal** `all` that is not a CSS-wide keyword (`all: 9px`,
  `all: red`) is no declaration, and nothing it covers moves — both
  references drop it at parse time, and the engine keeps that.

The substitution cannot happen where the cascade applies the `all`: a
sheet's `all: var(--kw)` is applied before the element's inline `--kw` is
stored, and substituting there read the guaranteed-invalid value for every
inline-declared name. Storing the raw text and answering it at the read is
what makes the two orders one answer; the CSSOM write paths
(`setProperty`, `cssText`, the parsed `style` attribute) reach the same
read and answer the same, and `style.all` reads the raw text back as
Chromium's does.

Fifteen answers are pinned by
`tests/suites/1338-all-resets-through-a-var-as-through-a-keyword.cpp` — the
keyword family on the task's own example, the guaranteed-invalid value
inline and from a sheet, the fallback, the uppercase `VAR()` and custom
name, the custom `inherit` and `unset` that find no parent, the empty
value, the per-property application of a substituted length and of a
substituted colour, and the two literal drops — every one measured on
Chromium 158.0.0 before it was pinned. The whole `all`-family probes of the
row's hour — six pages, thirty-one computed answers — agree with Chromium
158.0.8127.0 line for line.

Two neighbours are named and left: an inline `all: revert-layer` rolls to
the user-agent layer here where Chromium rolls to the author sheet's own
declarations — that is row 73's disagreement about `revert-layer` and the
layers, and it did not move; and the cascade that paints
(`StyleResolver::resolve_style`, `src/css/StyleResolver.cpp`) keeps the
Phase 893 keyword law and still answers a var-carried `all` as if it were
not there — the painted side of the same pages is the paint cascade's own
question, and nothing of this phase touched it.

## Files

`src/js/DomStyleBindings.cpp` — the `all` handler in `compute_block`;
`tests/suites/1338-all-resets-through-a-var-as-through-a-keyword.cpp` — new.

## Described in

[task 806](../tasks/806-all-resets-nothing.md)
(row 26 of AGENTS.md's table),
[finding 806](../findings/806-what-three-implementations-answer.md) (cause 3).
