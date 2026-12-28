# Finding 1510 — `get` was an accessor modifier unless a name followed, and `*` is not a name

**Finding 1510, Phase 1510.** `JsParser::parse_class` (`src/js/JsParser.cpp`)
took `get`/`set` as an accessor modifier whenever the next token was not
`(`, `=`, `;` or `}`. That test answers "can something else follow?" — for a
field's initialiser, its terminator, a method's parameter list — but the
question the grammar asks is narrower: "can a ClassElementName follow?".
A generator's `*` is the one common token that passes the first test and
fails the second, so `get\n*a() {}` (and `set\n*a(x) {}`, and both `static`
spellings) died with "Unexpected token '*'" where the source is a field
named `get`/`set` ended by ASI, then a generator method.

The fix adds `*` to the lookahead at that one site only — not to the shared
`can_follow_modifier`, which also guards `static` and `async`, for whom a
following `*` really is the generator modifier. The field branch below it
already ends elements by ASI (`consume_semicolon` accepts a line
terminator), so no other code changed; and the one-line spelling still
errors there, which a probe against Node v22.22.3 confirms is the shared
answer. A generator *getter* (`get *x() {}` as an accessor) was already
rejected by the getter-plus-generator check further down; it remains
rejected, now by the field branch instead, with the same SyntaxError class.

Two test262 tests gained (`grammar-field-named-{get,set}-followed-by-generator-asi`),
none lost in the graded set (15,639 → 15,641 of 15,686 at the pinned commit,
base `7ecdc91`), and
`tests/suites/1510-a-class-field-may-be-named-get-or-set-before-a-generator.cpp`
pins the shapes. Nothing else read the old behaviour: `async` had its own
line-terminator guard already, which is why `async\n*a() {}` parsed before.
