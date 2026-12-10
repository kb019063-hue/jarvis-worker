# EOF recovery must keep token boundaries

**Finding 998.** The original Phase 973 diagnosis described an unclosed
`calc(1px` as invalid by grammar. CSS Syntax 3 §5.5.10 instead returns a
function at EOF, and §5.5.9 does the same for an open simple block. The
calculation's contents still have to satisfy the property's value grammar.
Both jsdom 31 and Chromium 158 serialize that width as `calc(1px)`, including
when it is nested in another open `calc()`; both reject a missing operand.

Simply appending parentheses and using this engine's old function fallback
would accept invalid calculations. Even a stricter parser is insufficient if
it sees text after the old declaration paths have discarded comments or
decoded escapes: `calc(1/**/px` contains a number and an identifier, not the
dimension `1px`; `calc(1px + \\28 2px` contains an escaped delimiter, not a
parenthesis. The 26-case probe caught both errors in an initial patch. Phase
998 retains source for this EOF-recovery slice and requires the shared typed
and folded math parser to accept it. It rejects unsupported lexical cases
rather than pretending to be a tokenizer.

The prior code also removed a trailing `!important` inside an open function as
though it were declaration priority. The declaration parser now only extracts
priority at top level. The original mismatch is fixed, not a general repair of
all function parsing or property grammars.

The landing comparison also found that the CSSOM parser sliced a style rule at
its `}` even when that character was inside an open calculation. Treating the
slice's end as EOF then accepted invalid declarations. The rule parser now
keeps the brace inside the value and retains comments at true EOF. The initial
patch also exposed existing computed-style gaps for viewport units and
percentage heights; EOF recovery excludes those until they can be resolved.
Against the landing page's original main and Chromium, the revised change
mends 2,630 lines and loses none of 17,157.

Phase: `docs/phases/998-recovering-length-calculations-at-eof.md`.
Task: `docs/tasks/973-an-unclosed-calc-is-dropped.md`.
