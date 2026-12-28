# A declaration in a single-statement body is refused

A body that takes one statement — `if`/`else`, `do`, `while`, `for`, `with`,
a label — takes a Statement, and a declaration is not one. `if (x) async
function f() {}`, `do let x = 1; while (y)`, `for (;;) class C {}` are all a
parse-time SyntaxError, in both modes; a plain `function` is refused there too
except in sloppy `if`/`else` bodies (Annex B.3.4) and sloppy label bodies
(Annex B.3.5), and a labelled declaration is never a body
(`if (x) lbl: function f() {}` throws even sloppy). The engine's statement
parsers all call `parse_declaration_or_statement` for their bodies, which
accepts every declaration in every position: only `with` has the guard (Phase
246), so 122 negative test262 tests fail with *expected SyntaxError* — the
file runs into `$DONOTEVALUATE` instead of refusing to parse — plus one
runtime collision in the same family (the restricted-global rule, still open
below). Node v22.22.3
throws on every one of the shapes and runs every one of the exemptions
(sloppy `if`/`else` and label plain functions, `switch` case plain functions
in both modes since a case takes a StatementList, blocks, `var` bodies,
`if (x) async () => {}`), and the engine already agrees on all the
exemptions but one: where the goal excludes declarations, `let` is the
identifier with ASI doing the rest, and the engine read the declaration
everywhere.

**Done in Phase 953** ([phase](docs/phases/953-declaration-in-a-single-statement-body-is-refused.md),
[finding](docs/findings/953-every-body-took-a-declaration.md)): one guard,
`parse_single_statement_body`, serves the `if`/`else`, `do`, `while` and
`for` bodies, and the label case routes its own body by the same lookahead;
`with`'s guard learned the `[`-only `let` rule. 122 negative tests flip to
passing, and 12 positive `let`-newline tests flip with them (8 `let-block`,
4 `let-identifier` — the ASI reading), +134 with 0 lost on the paired run.
The one acceptance change is `let` where the goal excludes declarations:
bodies and label bodies take it as the identifier now, as Node does.

**Done in Phase 965** ([phase](docs/phases/965-strict-mode-octals-template-escapes-and-numeric-separators.md),
[finding](docs/findings/965-lexer-dropped-strict-octals-and-separator-rules.md)):
`JsToken` now records `is_legacy_octal` (for `0[0-9]+` numeric literals and
string `\0[0-9]+` / `\1`–`\9` escapes) and `has_invalid_template_escape`
(for `\0<digit>`, `\1`–`\7`, `\8`, `\9` inside templates); `scan_number`
enforces numeric separator placement across decimal, radix, fraction, and
signed-exponent parts and refuses `.fraction`/`exponent` on legacy octal
integers; and `parse_primary`, `parse_property_name`, and `parse_template`
enforce strict-mode and untagged-template rejections (+65 test262 passes, 0
lost: 45 numeric/separator, 16 strict string/prologue, 4 template octal
escapes).

**Done in Phase 968** ([phase](docs/phases/968-an-async-or-generator-function-redeclared-in-a-sloppy-block-is-refused.md),
[finding](docs/findings/968-every-function-counted-as-plain.md)): one
predicate in `is_block_function` — the Annex B.3.2 sloppy exemption holds
only when every same-named function is plain — and the switch flips with
the block through the shared checker (+30 test262 passes, 0 lost: the 15
`block-scope/syntax/redeclaration` and 15
`switch/syntax/redeclaration` cases).

**Done in Phase 978** ([phase](docs/phases/978-for-heads-templates-sloppy-let-and-restricted-globals.md),
[finding](docs/findings/978-remaining-early-errors-and-restricted-globals.md)):
closes the remaining negative-parse items and paired positive cases (+20
test262 passes, 0 lost on the full `language` + `annexB` run — 0 remaining
*expected SyntaxError* across all 24,101 tests): C-style `for (let/const ...)`
head/body `var` clash checks, `for (async of ...)` / `for (let ...)` lookahead
and `for await` `of`-only checks; arrow `()\n=>` ASI rejection and single-param
`yield`/`let`/`await` arrows; `?.` before a tagged template; pure-lookahead
tagged-template invalid `\x`/`\u`/`\0<digit>`/`\1`–`\9` escapes (`cooked` entry
`undefined` in both tree-walker and bytecode VM) plus `\r\n`/`\r` raw line
continuation normalization; sloppy `let` identifier/label dispatch and
`await:`/`yield:` labels across blocks, `for`, `switch`, and `with`; and
`GlobalDeclarationInstantiation` (§16.1.7) restricted-global rejection plus
preserving shadowed configurable globals on `globalThis` (`let Array;`).

## Files

`src/js/JsParser.cpp`, `include/litebird/js/JsParser.hpp`,
`src/js/JsLexer.cpp`, `include/litebird/js/JsLexer.hpp`,
`src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`,
`tests/suites/953-*.cpp`, `tests/suites/965-*.cpp`,
`tests/suites/968-*.cpp`, `tests/suites/978-*.cpp`

## Described in

ECMA-262 §12.9.3 (Numeric Literals & Numeric Separators), §12.9.4 (String
Literals), §12.9.6 (Template Literals), Annex B.1.1 / B.1.2, §14 (Statement
vs Declaration), §14.5.1 (expression-statement lookahead), Annex B.3.4/B.3.5;
test262 `language/statements/*/decl-*`,
`language/statements/if/if-*`, `labelled-fn-stmt-*`,
`let-array-with-newline`, `let-block-with-newline`,
`let-identifier-with-newline`,
`language/block-scope/syntax/function-declarations/in-statement-position-*`,
`language/statements/labeled/decl-*`,
`language/literals/numeric/{legacy-octal-*,non-octal-*,numeric-separators/*}`,
`language/literals/string/legacy-*`,
`language/expressions/template-literal/invalid-legacy-octal-*`,
`annexB/language/expressions/template-literal/*`;
`tools/conformance/run_test262.py`

## Note

Look first, then route: the guard classifies through `name :` labels at the
one token that decides (`function`, `async` before `function` on its line,
`class`, `const`, `let`), because parsing first cannot see the newline `let`
crossed — `if (x) let` then `y = 1` is the body `let;` and a second
statement, and only `let [` is a declaration here. Whatever else `let`
precedes, the guard routes to the statement parser, which already knew ASI;
same-line `let y = 1` still refuses, as a statement it cannot parse. The
exemptions are load-bearing — sloppy `if`/`else` and label plain functions,
case-clause everything, `var` bodies — and each has passing tests today; the
guard parses exactly those by the same call it always used. `with` keeps its
own guard from Phase 246, with the same `[`-only `let` rule.
