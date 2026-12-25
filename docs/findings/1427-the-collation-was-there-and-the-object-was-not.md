# The collation was there and the object was not

Finding 1427, of [phase 1427](1427-intl-collator-compares-the-way-its-options-say.md).

Phase 60 landed a UCA 17.0 root collation — the sort keys, the three-level
comparison, the accent and case weights — behind
`String.prototype.localeCompare`, and took `make diff-strings` to
50,580 / 50,580. Nothing was built on top of it for six hundred phases. `Intl`
grew around it instead: `NumberFormat` in 1311, `DateTimeFormat` in 1321, its
components in 1364, `ListFormat` in 1384, `PluralRules` in 1391 — and a page
that asked for `Intl.Collator` was told, by the engine, that no such
constructor existed, while the comparison it wanted had been there all along.

The gap is not the algorithm. It is the *object*: ECMA-402 §10 is almost
entirely about which of five options win, in what order, and what
`resolvedOptions` then says — `usage`, `sensitivity`, `caseFirst`, `numeric`,
`ignorePunctuation`, plus the `-u-kf-`, `-u-kn-`, `-u-ks-` and `-u-co-`
keywords of the requested tag. Writing it meant reading Node v22.22.3 rather
than deriving it, because three of those answers cannot be derived at all:

- **`usage` decides nothing.** In ICU, `usage: "search"` names a different
  comparison in principle; in Node v22.22.3 it changes no answer here, and
  the resolved sensitivity stays `variant` unless the caller names one. The
  engine's own `localeCompare` maps `usage: "search"` to sensitivity `base`,
  so a collator built by passing the same options through would have been
  wrong in a way no comparison row in this suite would have shown if the rows
  had stopped at `sort`.
- **`-u-ks-level1` is ignored.** The keyword names a strength; ICU's collator
  does not take it from there. `new Intl.Collator("en-US-u-ks-level1")` answers
  sensitivity `variant`, and the tag comes back without the keyword.
- **`-u-kf-` and `-u-kn-` are kept** — in the options *and* in the resolved
  locale, which answers `en-u-kf-upper` and `en-u-kn`.

And one the engine refuses instead of reproducing: a `-u-co-` keyword with any
value but `default` is a `RangeError` naming it. Node echoes `de-u-co-phonebk`
and answers `collation: "default"`, which is to say it never applies the
tailoring either; an engine with no tailorings should say so rather than echo
a word it does not honour.

The measurement is in
`tests/suites/1427-intl-collator-compares-the-way-its-options-say.cpp`: 171 rows
and 26 rows, every one Node's answer, with `recv`, `resolvedRecv` and
`localeExt` marked as the three that are not, and the reason beside each.

What a later phase should know before touching this: `compare` reads `this`
through the same exotic state the rest of `Intl` uses, so the fast path is a
straight call into `unicode::locale_compare_utf16` with an options struct
filled from the state — no per-comparison option parsing, and no allocation
beyond the two `std::u16string` copies a non-ASCII pair already cost
`localeCompare`.
