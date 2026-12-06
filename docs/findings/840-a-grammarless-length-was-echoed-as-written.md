# Finding 840: a grammarless property echoed its zero as written

`perspective: 0` read back `0` where jsdom 31.0.0 and Chromium 158.0 both read
`0px`. The computed-value path was never wrong: `resolved()` ends in
`is_length ? px_text(px) : value`, and `px_text` writes a zero length the way
CSSOM §6.2 says (`0px`). The declaration never reached it as a length.

**The one place and the door to it.** A bare `0` is written `0px` in exactly
one function — `normalize_length` (`src/js/DomStyleBindings.cpp`) — and a
declaration reaches that function only through `property_rules()`, where each
property's grammar is a `PropertyRule`. `margin-top: 0` reads `0px` because
`margin-top` has a `LengthOrAuto` rule and its declaration is normalised at
the door (both the CSSOM door, `store()`, and the stylesheet door, whose
declarations are canonicalised through the same `normalize_value`).
`perspective`, `column-width`, `text-underline-offset`,
`text-decoration-thickness` and `stroke-width` had **no rule at all**, so
their declarations fell to the echo branch — stored exactly as written — and
a written `0` is not `0px`. The row's phrasing ("a property with a `Length`
rule keeps the number when it is zero") predates Phase 809: with the current
code every ruled length converts, and the grammarless are the ones that do
not. The task file's own Note said it: *check whether `perspective` is in
`property_rules()` at all before assuming the conversion is the bug*. It is
not, and the conversion was never the bug.

**What the measurements say the grammars are.** Each rule Phase 840 added was
measured against both references before it was written (the table is in the
phase write-up). Two facts are worth the finding's own lines:

- **A refused declaration falls back to the initial value**, so a grammar's
  refusals are only correct if the initial-value table knows the property.
  `text-decoration-thickness` and `text-underline-offset` had no entry there:
  an undeclared one read back the empty string where both references read
  `auto` — the same table gap that makes `caret-shape` answer empty today.
- **SVG geometry takes a bare number** (`stroke-width: 10` is ten user units;
  SVG 2 §11.13), where the other four refuse one. The two references disagree
  on what a bare number *reads back* (jsdom 31 keeps `10`, Chromium 158 reads
  `10px`), so the lane grades nothing there and the grammar's number branch
  keeps it written — the paint path is what reads it.

**What looked like the same bug and is not.** `border-spacing: 0` (both
references `0px`) sits behind a different cause: this engine's read-back
writes *two* components where the references write what was written
(`border-spacing: 5px` → `5px 5px` here, `5px` in both), so its zero cannot
agree before its serialisation does — a row of its own now.
`stroke-dashoffset: 0`, `perspective-origin: 0` and `letter-spacing: 0` are
each graded nowhere because the two references disagree on them. And the
zeroes of `orphans`, `widows`, `zoom`, `scrollbar-width`, `aspect-ratio` and
`caret-shape` are values their grammars do not take being stored — the row
`docs/tasks/814-a-value-the-grammar-does-not-take-is-stored.md` — where the
unit is not the question.

**Where the numbers moved.** `tests/computed/ledger.txt` 83 → 80 on this change (the three
`perspective` answers); after the merge of `main`, whose own landed family fixes had brought the
ledger to 74, the lane stands at 71 and exact. The style-API lane is untouched at 69 and its
corpus asks none of the five properties. Nothing the two references agree on moved
the wrong way: the run is exact, the mutation control reports only what it
moved, and `opacity: 0`, `z-index: 0` and the other number-typed zeroes read
`0` still — the control a blanket "zero becomes px" would have broken.
