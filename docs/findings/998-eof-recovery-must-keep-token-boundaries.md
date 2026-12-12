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
mends 2,657 lines and loses none of 17,157.

A second landing page showed that preserving `}` in `calc(1px + 2px } )`
exposed a different permissive path: the old closed-calc fallback accepted it.
After a stray rule-internal brace, the declaration parser now refuses that token
inside non-custom `calc()` rather than allowing the fallback. The identifier is
decoded as a token, so `c\\61 lc(...)` cannot bypass the guard; escaped braces,
strings and comments are not turned into syntactic braces. The 20,035-line
second page and a 3,781-line delimiter page both have zero losses against
Chromium 158 and main `79575bf` with this change. Other pre-existing invalid
closed calculations remain outside this bounded repair.

Junco found a third way the old parser could leak through recovery: it accepts
`+ 1px` as a unary plus and a length, but CSS tokenization makes a standalone
`+` delimiter there. The EOF path now requires a unary sign to be adjacent to
a numeric token, while leaving the shared closed-calc parser unchanged. The
1,800-line return page and a 9,600-line sign-and-nesting page both have zero
losses on the change combined with main `d71ee55`, against Chromium 158.

The next return found three further boundaries: an escaped name could hide an
open calc until *after* its arguments were decoded; an unclosed sheet rule
passed comments to the declaration parser where they were removed without the
separator the old rule scanner had supplied; and a raw depth counter mistook
an escaped `(` for a function when reading priority. The fix recognizes the
function-name token before decoding its arguments, supplies the old separators
for ordinary rule declarations, and scans escapes when deciding priority. It
keeps pre-existing variable-substitution paths and comment handling inside
open shorthand calculations. An extra adoption control also exposed decoded
escaped parentheses in serialized internal sheet text swallowing a following
rule; that internal reparse is bounded without changing public CSSOM text.
The 15,661-line and 8,142-line return pages and expanded controls are zero-loss
against main `10e357f3` and Chromium 158. The old deferred-variable behavior,
and unrelated CSSOM and layout differences, remain outside this fix.

A later main began validating the result of `var()` substitution with the
same value validator. The original EOF recovery was called there too, although
substituted text is not a fresh CSS input: `margin-left: calc(var(--u)
!important` became 8px instead of the initial value. EOF recovery is now an
explicit declaration-input operation, not the validator's default. On main
`c28f7f49` the variable sheets and a separate 4,753-answer substitution and
layout probe lose no lines; the 19 variable-sheet losses found during the
first integration check are gone.

Phase: `docs/phases/998-recovering-length-calculations-at-eof.md`.
Task: `docs/tasks/973-an-unclosed-calc-is-dropped.md`.
