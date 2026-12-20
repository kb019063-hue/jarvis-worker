# A `var()` makes a declaration valid when it is parsed

**Found in Phase 1204** ([phase](docs/phases/1204-a-declaration-holding-a-var-is-valid.md)).

CSS Variables 1 §3.1 says a declaration whose value holds a `var()` function is
valid when it is parsed, and that the property's grammar is the one applied
after substitution, at computed-value time. This engine applied the grammar at
parse time unless the value was *nothing but* a `var()`, so
`color: url("x") var(--x)`, `display: var(--x) nonsense` and
`width: calc(10px + var(--x))` were refused by both doors — a sheet's
declaration list and `element.style.setProperty` — where Chromium 158 keeps
them, and `CSS.supports` answered false for each.

The rule now reads the value for a `var()` token anywhere (`css_holds_var_function`
in `CssText.hpp`), an escaped paren closing nothing and a quoted string holding
no token of its own. 94 readings of the escaped-token page are mended, 0 lost.

What it does not decide: a declaration for a property the engine has no name
for (`counter-set`), which is dropped before its value is read; and the
priority a `setProperty` value carries (`var(--x) !important`), which this
engine keeps inside the value.
