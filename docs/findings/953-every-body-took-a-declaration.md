# Every body took a declaration

**Finding 953, Phase 953.** Every body parser in `src/js/JsParser.cpp` —
`if`, `else`, `do`, `while`, both `for` tails — called
`parse_declaration_or_statement` for its one statement, which accepts every
declaration in every position. Only `with` had the guard (Phase 246). So
`if (x) async function f() {}`, `do let y = 1; while (x)`,
`for (;;) class C {}` all parsed and ran, and so did a plain `function` in a
loop body in sloppy mode, where Annex B.3.4 (sloppy `if`/`else` bodies) and
B.3.5 (sloppy label bodies) are the only exemptions the language has. 122
negative test262 tests failed with *expected SyntaxError* — the file ran
into `$DONOTEVALUATE` instead of refusing to parse.

The `let` half is subtler than a missing refusal. A body takes a Statement
and a label a LabelledItem, and neither goal includes a declaration — so
`let` there is the identifier, not the declaration, with ASI doing the
rest. `if (false) let` then a newline and `x = 0` is the body `let;` and a
second statement: Node assigns the global and answers 0. The engine read the
declaration in every position, so it made a block-scoped `x` that was never
reached — and `do let` across a newline it accepted too, where Node throws,
because the ASI split leaves `do let;` with no `while` after it. The one
exception is `let [`, which the ExpressionStatement lookahead excludes
whatever the newline: `if (x) let` then `[a] = b` is a SyntaxError in both
engines, declaration by elimination.

The first version of this fix parsed the body and inspected the tree, which
cannot see the newline `let` crossed: four positive
`let-identifier-with-newline` tests went red. The guard that landed looks
first instead — through `name :` labels, at the one token that decides —
and routes `let` everywhere but before `[` to the statement parser, which
already knew ASI. `with`'s own guard had the same newline blindness
(`with (o) let` then `x = 1` threw here, runs in Node); its
`is_let_decl_start` is now the `[`-only rule, and Phase 246's suite still
passes unchanged.

Untouched on purpose: the sloppy `if`/`else` and label plain functions parse
by the same call they always did, so whatever B.3.4/B.3.5 hoisting arrives
later inherits their trees; case clauses take a StatementList and are not
guarded; and `let` as an identifier in a *block* (`{ let = 1; }` runs in
Node, throws here) is the same dispatch one level up, left for its own
phase.
