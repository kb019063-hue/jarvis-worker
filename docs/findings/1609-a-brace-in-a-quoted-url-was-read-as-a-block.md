# Finding 1609 — a brace in a quoted `@import` URL was read as the start of a block

**Status: fixed** for `insertRule` of an `@import` whose quoted URL holds a brace.
Still open: the rest of task 853 (the subset parser's EOF-closed strings, URL
functions and CSS escapes).

**Severity:** a page that inserts a valid `@import` with a braced data URL gets
`SyntaxError` and no rule.

**Cause.** The statement check in `parse_inserted_rule` used `find('{')` on the
whole text, so a brace inside quotes was taken for a block.

**Evidence.** Probe on the build before the change: both braced-URL forms throw
`SyntaxError`; `@import url("x.css");` inserts. After the change all three
insert. Suite 1609 is red on `main` and green here.
