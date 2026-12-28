# A product term of a calc() sum was written without its parentheses, and a form both references refuse was kept as a declaration

Phase 1142's finding. The declaration echo kept the text of any `calc()`
whose sum held a product of a comparison function (`calc(min(10px, 2em) * 2
+ 1px)` read back as written, where jsdom 31.0.0 and Chromium 158.0 both
write `calc(1px + (2 * min(10px, 2em)))`), and it kept the text of values
both references drop: a number for a length (`calc(2)`), a time or an angle
for one (`calc(1s)`), two lengths multiplied (`calc(1px * 2em)`), a min()
across types (`min(1, 1s)`), a clamp that is not three arguments, and a
closed text that does not parse (`calc(1px + )`). Each of those read back as
a declaration here and as nothing in both references.

**Origin.** `canonicalize_calc_folded` (`include/litebird/css/Calc.hpp`,
Phase 932) folded a sum into one map keyed by unit, refused a second
comparison function or a coefficient other than one (their order was not
measured), and had no type walk: a failure fell through to "keep the text",
which is right for `var()`, a division by zero (Phase 1057) and an exponent
form (the references disagree), and wrong for the forms above. The keep rule
in `normalize_length` (`src/js/DomStyleBindings.cpp`) asked only for
operator spacing, so a balanced `calc(1px + )` had spacing and was kept.

**What changed.** The folded value carries its non-plain terms in written
order beside the map that sorts the plain ones; a product term of a sum is
written in parentheses with the folded scalar first (`/2` as `0.5 *`), a
sum that holds a function stays whole inside its product, and a coefficient
of one is no product. `type_mask` walks the tree for the types (a bitmask of
number, length, percentage, time, angle; 0 is the refusal), and
`calc_refused` gives the caller that wants a length the verdict: bad
spacing, a closed unparsable text (past `Parser::kMaxDepth` the text is
kept — the deep nest is pinned by `computed_style_answers_for_every_property`),
or a type a length may not have. The phase write-up is
[Phase 1142](../phases/1142-a-calc-sum-writes-its-products-as-parenthesized-terms.md).

**Still open.** The exponent forms, `min(1px, 2em, 3px)` and a division by
zero are left as the task leaves them (the first and second because the
references disagree, the third because Phase 1057's echo would be laid out).
`abs()` and `sign()` fold in both references (measured in this phase:
`calc(abs(1px))` is `calc(1px)`, `calc(sign(1px) * 2em)` is `calc(2em)`) and
are not in the row's list; they are left as written, and are the next row
this task wants.
