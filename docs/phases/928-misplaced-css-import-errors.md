# Phase 928 — a misplaced CSS import has a hierarchy error

Phase 853 found that `insertRule('@import "x.css";', sheet.cssRules.length)`
reported `SyntaxError` after a style rule. Chromium 158 and jsdom 31 instead
report `HierarchyRequestError`, because the import parses but cannot follow a
non-import rule. This was the last 200 answers in the rule-list ledger.

## Measurement and change

An independent probe asked both references about quoted URLs, `url()` URLs,
case, comments, optional semicolons and media queries, before and after an
existing style rule, in an empty sheet, in a constructed sheet, in a media
rule, and at an out-of-range index. Both report `HierarchyRequestError` for a
valid import after a style rule and within a media rule; `IndexSizeError`
precedes syntax and placement; malformed `@import;`, unquoted non-URL values,
two rules and a second semicolon produce `SyntaxError`. Constructed sheets
reject even valid imports with `SyntaxError`. Both accept legal imports at the
start of ordinary sheets and expose a CSSImportRule. A malformed block-form
import was rejected by Chromium but accepted by jsdom; it is not assumed valid.

The insertion paths now recognize a deliberately conservative subset: a
quoted URL or a simple `url()` and a balanced optional media prelude, without
extra rules or blocks. For that subset a non-constructed sheet with an earlier
rule, or a media rule, reports `HierarchyRequestError`; out-of-range indices
are still checked first. No fake import object is inserted. Since this engine
cannot store or load import rules, a valid import at a legal position remains
unsupported (`SyntaxError` here); the task remains open. EOF-closed strings
and URL functions, complex escapes, namespaces and real import ordering are
also not claimed as handled. This is not a full CSS Syntax parser.

## Verification

* `make suite SUITE=tests/suites/928-misplaced-import-errors.cpp` passes one
  suite, covering placement, URL forms, comments, constructed sheets, nested
  media, invalid input, indices and unchanged rule lists.
* `make diff-rules`: 200 cases, 7,718 graded answers, no exclusions,
  unanswered answers or refusals. On starting main, 200 disagreements fall to
  zero: exactly 200 `sheet:bad:import` answers, with no new disagreements.
  The ledger was written from the measured run. This does not prove that
  untested legal imports or other CSSOM operations are complete.
* An outside-corpus `tools/conformance/compare_with_jsdom.py` page covering
  quoted and URL imports, invalid syntax, index precedence and unchanged rule
  count had 5/7 matching lines before and 7/7 after.
* After merging main, `tools/watch/try.sh` compared a separate 40-line page in
  Chromium, on main and on this branch: 10 differences on main, two with the
  fix, eight healed, **zero lost**. The remaining two are the unsupported
  valid import at a legal position and its list length.
