# Remaining early errors, template escapes, sloppy `let`, and restricted globals

**Finding 978, Phase 978.** After Phases 953, 965, and 968, every remaining
*expected SyntaxError* across all 24,101 tests in test262's `language` and
`annexB` directories came from six small, distinct gaps (9 negative tests and
11 closely paired positive tests, 20 total):

1. **C-style `for` head scope (`src/js/JsParser.cpp`):** `finish_for_each`
   already pushed a temporary `m_scope_names` frame filled with the head's
   lexical names and checked `check_scope_bindings` after parsing the body, but
   the C-style `for (let/const ...)` path right below it did not.
2. **Unparenthesized `for`-of lookahead & `for await` (`src/js/JsParser.cpp`):**
   `parse_for_statement` parsed `async` or `let.x` as an ordinary expression
   without enforcing ECMA-262 §14.7.5's `[lookahead ∉ { let, async of }]`
   restriction once `of` appeared, and did not forbid `for await` with `in` or
   `;`. Checking `starts_async_of` only when `is_of` keeps `for (async of =>
   {}; false;) {}` valid while rejecting both `for (async of [1]) {}` and `for
   (async\nof [1]) {}`.
3. **Arrow ASI, contextual single-param arrows, and optional-chain templates
   (`src/js/JsParser.cpp`):** `is_arrow_ahead()` omitted `!newline_before` on
   `=>` (unlike the `async (...) =>` check lines below); the non-async
   single-parameter arrow branch checked only `Identifier` instead of
   `Identifier | Yield | Await | Let`; and `parse_call_or_member()` accepted a
   tagged template without checking `has_optional_link`.
4. **Template Literal Revision & raw line continuations (`src/js/JsLexer.cpp`,
   `src/js/JsParser.cpp`, `src/js/JsEval.cpp`, `src/js/BytecodeCompiler.cpp`):**
   Phase 965 flagged octal escapes in templates, yet `scan_escape` still threw
   unconditionally on malformed `\x` and `\u` escapes, `scan_template` copied
   `\\\r\n` / `\\\r` escape slices verbatim into `raw` without normalizing line
   terminators to `\n`, and `TaggedTemplateExpr` discarded
   `has_invalid_template_escape` instead of supplying `undefined` in `cooked`.
   Using pure lookahead in `scan_escape` (returning immediately without
   advancing past `x`/`u` on malformed template escapes) handles embedded
   `${expr}`, `` \` ``, `\r\n`, and lone high surrogates (`\uD83D\u12`) with no
   backtracking state, and carrying `cooked_invalid` on `TaggedTemplateExpr`
   keeps both the tree-walker (`eval_tagged_template`) and bytecode VM
   (`OpUndefined`) identical.
5. **Sloppy `let` dispatch and contextual labels (`src/js/JsParser.cpp`):**
   `parse_declaration_or_statement` and `parse_for_statement` treated every
   `JsTokenType::Let` token as a declaration in sloppy mode, refusing `{ let =
   1; }`, `for (let = 3;;)`, and `for (let in obj)`. Meanwhile `break` and
   `continue` already accepted `Yield`, `Await`, and `Let` labels, while label
   definitions, `classify_body_target`, and `with`'s label scan accepted only
   `Identifier`. Sharing `is_label_token` and `is_let_binding_start` aligns all
   four sites with ECMA-262 and Node `v22.22.3` (including treating `let`
   followed by `yield`/`await` across a newline as a declaration attempt inside
   generators/async functions).
6. **GlobalDeclarationInstantiation (§16.1.7, `src/js/JsEval.cpp`):**
   `run_program` checked global lexical conflicts for `var` and `function`
   declarations, but never checked `program.lexical_decls` against permanent
   bindings (`undefined`, `NaN`, `Infinity`) or non-configurable own global
   properties (prior script `var`/`function` declarations or
   `Object.defineProperty(..., {configurable: false})`). Conversely, when a
   top-level `let Array;` shadowed a configurable built-in binding stored lazily
   in `m_global_env`, `declare_lexical` overwrote the slot in place so
   `this.Array` became `undefined`. Checking non-configurable collisions before
   hoisting (while keeping cross-`js.eval()` lexical-over-lexical
   re-declarations REPL-like so existing `TestPage` unit suites such as
   `278-the-poison-pill-is-an-object.cpp` continue to pass; same-script
   duplicates still fail at parse time) and materializing shadowed configurable
   bindings onto `m_global_object` before `declare_lexicals` fixes both
   `decl-lex-restricted-global.js` and `decl-lex-configurable-global.js`
   without breaking `eval("let undefined;")` or block-scoped `{ let undefined =
   2; }`.
