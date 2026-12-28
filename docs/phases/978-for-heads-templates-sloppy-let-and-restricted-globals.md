# For-head rules, template escapes, sloppy `let`, and restricted globals

**Phase 978, [finding 978](../findings/978-remaining-early-errors-and-restricted-globals.md).**
Closes the last open items on
[task 953](../tasks/953-a-declaration-in-a-single-statement-body-is-refused.md)
(row 76 in `AGENTS.md`). After Phases 953, 965, and 968, nine negative
test262 tests still failed with *expected SyntaxError* across the entire
`language` + `annexB` tree (24,101 tests run), alongside eleven directly
related positive tests for sloppy `let`, contextual labels, `yield =>`,
tagged-template invalid escapes, raw CRLF/CR template line continuations, and
configurable-global shadowing. All twenty now pass with zero regressions and
zero remaining *expected SyntaxError* failures across `language` + `annexB`.

## What changed

- **C-style `for`-head scope & `for`-of lookahead (`src/js/JsParser.cpp`):**
  - `parse_for_statement` pushes a lexical scope holding the head's bound names
    for C-style `for (let/const ...)` loops and runs `check_scope_bindings` once
    the body parses (matching `finish_for_each`), rejecting `for (let x;;) {
    var x; }` and `for (const x = 0;;) { var x; }` (§14.7.4.1).
  - Unparenthesized `for`-of heads record `starts_with_let` and
    `starts_async_of` before parsing the initializer expression and reject only
    when `of` follows (§14.7.5), so `for (async of [1]) {}` and `for (let.x of
    [1]) {}` throw while `for (async of => {}; false;) {}`, `for ((async) of
    [1]) {}`, `for ((let) of [1]) {}`, and `for (let of of [1]) {}` stay valid.
  - Sloppy `for (let ...)` dispatches on `is_let_binding_start(peek(1).type)`
    so `for (let = 3;;)`, `for (let;;)`, and `for (let in obj)` parse as LHS
    identifier expressions while `for (let[0] = 1;;)` and strict-mode forms
    still fail. `for await` rejects `in` and C-style `;` loops.
- **Arrows & optional-chain tagged templates (`src/js/JsParser.cpp`):**
  - `is_arrow_ahead()` requires `!newline_before` on `=>`, rejecting `()\n=>
    {}` and `(x)\n=> x` (§15.3).
  - Single-parameter non-async arrows accept `is_label_token` (`Identifier`,
    `Yield`, `Await`, `Let`), letting `parse_arrow_function` /
    `consume_binding_identifier` enforce strict, generator, async, and module
    restrictions.
  - `parse_call_or_member()` rejects a template literal when `has_optional_link`
    is set (§13.3.9.1), leaving parenthesized `(a?.b)\`ok\`` valid.
- **Template Literal Revision & raw line continuations
  (`include/litebird/js/JsLexer.hpp`, `src/js/JsLexer.cpp`,
  `include/litebird/js/JsParser.hpp`, `src/js/JsParser.cpp`,
  `src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`):**
  - `scan_escape` uses pure lookahead for `\x` and `\u` (including overflow-safe
    clamped `\u{...}` scanning); when `in_template` is true and an escape is
    malformed, it sets `*out_invalid_template_escape = true` without advancing
    past `x`/`u` so `scan_template` consumes trailing characters (`{`, `\r\n`,
    `${`, `` ` ``, `` \` ``) verbatim.
  - `scan_template` normalizes `\r\n` and `\r` to `\n` inside escape spans when
    appending to `raw` (§12.9.6.2 TRV).
  - `TaggedTemplateExpr` carries `cooked_invalid` (`std::vector<uint8_t>`);
    untagged templates still throw `SyntaxError`, while both `eval_tagged_template`
    and `BytecodeCompiler` emit `undefined` (`OpUndefined`) for invalid cooked
    segments.
- **Sloppy `let` in statement lists & contextual labels (`src/js/JsParser.cpp`):**
  - `parse_declaration_or_statement` routes sloppy `let` to `parse_statement()`
    or labeled-statement parsing whenever `!is_let_binding_start(peek(1).type)`
    (where binding starts are `Identifier`, `Yield`, `Await`, `Let`, `[`, `{`,
    even across line terminators — matching Node `v22.22.3` on
    `function* g() { let\nyield 1; }`, `{ let\n[0]; }`, `{ let\nvar z = 4; }`).
  - Labeled-statement parsing, `classify_body_target`, and `with`'s label scan
    accept `is_label_token` (`Identifier`, `Yield`, `Await`, `Let`), validated
    by `validate_identifier`, matching `break`/`continue`.
- **GlobalDeclarationInstantiation (§16.1.7, `src/js/JsEval.cpp`):**
  - Before hoisting or mutating `m_global_env` on non-`eval` scripts,
    `run_program` rejects top-level `lexical_decls` colliding with a permanent
    non-configurable binding in `m_global_env` (`undefined`, `NaN`, `Infinity`)
    or a non-configurable own property on `m_global_object` (prior script
    `var`/`function` or `Object.defineProperty(..., {configurable: false})`).
    Cross-`js.eval()` lexical-over-lexical re-declarations remain REPL-like so
    existing `TestPage` suites (such as `278-the-poison-pill-is-an-object.cpp`)
    can keep reusing top-level names like `class C {}` across separate
    `js.eval()` calls; same-script duplicates are still rejected at parse time.
  - Before `declare_lexicals` shadows a configurable `m_global_env` binding
    (such as `Array`), `run_program` materializes it onto `m_global_object`
    with its existing attributes so `globalThis.Array` stays intact while bare
    `Array` reads the lexical binding.
- **Unit suite:** `tests/suites/978-for-heads-templates-sloppy-let-and-restricted-globals.cpp`.

## Verification

- **test262, full `language` + `annexB` (`2e58f87d8350`, 24,101 run, 817 skipped modules):**
  `22,911 pass (95.1%) [fail 1186 skip 4]` → `22,931 pass (95.1%) [fail 1166 skip 4]`
  (**+20 fixed, 0 regressed, 0 remaining `expected SyntaxError`**).
- **test262, paired across 14 affected directories:**
  `before 3285 pass (94.8%)` → `now 3305 pass (95.4%)`
  (`20 pass in now and not in before; 0 pass in before and not in now`).
- **JS conformance:** `90/90` everyday (`100.0%`), `1154/1158` full (`99.7%`, 0 crashes, 0 timeouts).
- **Bytecode agreement (`make verify-bytecode`):** `950/950 agree`, `31/31 still refused`, `0 failures`, plus direct AST/VM assertions inside `tests/suites/978-*.cpp` and `bytecode_probe`.
- **Unit suites & repo checks:** `All 921 engine test suites passed successfully!` (including `tests/suites/978-for-heads-templates-sloppy-let-and-restricted-globals.cpp`), `check_{docs,rows,suites,ci_parts}.py` all 0 failures.
