# A declaration in a single-statement body is refused

**Phase 953, [finding 953](../findings/953-every-body-took-a-declaration.md).**
Every body parser in `src/js/JsParser.cpp` called
`parse_declaration_or_statement` for its one statement, so every body took
every declaration: `if (x) async function f() {}`,
`do let y = 1; while (x)`, `for (;;) class C {}` all parsed and ran, and so
did a plain sloppy `function` in a loop body, where Annex B.3.4 (sloppy
`if`/`else` bodies) and B.3.5 (sloppy label bodies) are the only exemptions.
Only `with` had the guard (Phase 246). And `let` under a body's Statement
goal is the identifier with ASI doing the rest — `if (false) let` then a
newline and `x = 0` is the body `let;` plus a second statement, which Node
runs — while the engine read the declaration everywhere and accepted `do let`
across the newline, which Node throws.

## What changed

- `classify_body_target` (`src/js/JsParser.cpp`, declared in
  `include/litebird/js/JsParser.hpp`) looks through `name :` labels — only
  `Identifier` labels, which are all this parser ever made — at the one
  token that decides: `function` (plain or, with a following `*`,
  generator), `async` immediately before `function`, `class`, `const`, and
  `let`. `let` is a declaration only before `[`, the ExpressionStatement
  lookahead that holds whatever the newline; anywhere else it is reported
  as the identifier so the caller can route it to the statement parser.
- `parse_single_statement_body(bool is_if_body)` serves the `if`/`else`,
  `do`, `while` and both `for` bodies. A plain function parses as before
  only on a label-free sloppy `if` or `else` body (B.3.4); every other
  declaration fails with a per-kind message, and non-`[` `let` takes
  `parse_statement` on a label-free body (sloppy `lbl: let = 1` still
  parses — at zero extra labels the inner label site routes it there).
- The label case classifies before it parses: async, generator, class and
  lexical targets fail (labelled-item is not a declaration), a plain
  function fails only in strict mode (sloppy B.3.5 parses), and `let` as
  identifier reaches the statement parser at the innermost site.
- `with`'s `is_let_decl_start` (Phase 246) is the same `[`-only rule: the
  old brace/identifier lookahead threw `with (o) let` across a newline where
  Node runs. Phase 246's suite passes unchanged.
- Untouched: case clauses take a StatementList and are not guarded; the
  sloppy `if`/`else` and label plain functions parse by the same call they
  always did, so later B.3.4/B.3.5 hoisting inherits their trees.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-base-985a --binary now=build/litebird --jobs 2
  language/statements language/block-scope language/expressions
  language/global-code` —
  **19,511 → 19,645 of 20,653 (95.1%), 134 gained, 0 lost** (identical
  figures before the merge to `985ac87d`, whose own +15 fell outside
  these directories).
- **test262, whole suite:** the paired run over `built-ins language annexB`
  with frozen binaries reads **38,073 → 38,207 of 47,967 (79.7%), 134
  gained, 0 lost**: the same 134 (the set diff against the targeted run is
  empty), all `language/statements/*` except five `language/block-scope`
  `in-statement-position-*` cases — 122 negative refuses (expected
  SyntaxError: `decl-*` families, `if-*`/`with-*` position cases, the 8
  `let-array-with-newline` lookahead cases, `labelled-fn-stmt`) plus 12
  positive ASI readings: the 8 `let-block-with-newline` cases and 4
  `let-identifier-with-newline` cases (for-await-of, for-in, for-of,
  with). Against the pre-merge base the same run read 38,058 → 38,192
  (the base reproducing the ledger to the test apart from one flaky
  `length-excessive-throws` timeout, failing content on both); the merge
  to `985ac87d` moved the base to 38,073 and the tree by the same 15.
  Recorded in `docs/metrics.json` (`make metrics` republishes
  `t262.full`).
- **Node v22.22.3 differential probes:** a 40-file matrix
  (single-statement bodies of every kind, labels, `with`, plus strict-octal
  and redeclaration controls) answers **37 identical, 4 differing — all four
  outside this phase** (strict legacy octal, octal-in-string, untagged
  `` `\8` ``, sloppy async-function redeclaration). The `let`-newline
  probes show the engine matching Node per shape: `if (false) let` across
  ASI assigns the global (`RAN [0,2,"number"]`), same-line `let x = 0`
  throws, `do let` across the newline throws (the ASI split strands `do
  let;`), `with (o) let` behaves per shape in all 8 probes, and strict
  `let` as identifier throws in all four placements.
- **Unit suites:** new `tests/suites/953-a-declaration-in-a-single-statement-
  body-is-refused.cpp` pins the refuses (every body kind, both modes,
  labels, `let`-newline arrays) and the accepts (sloppy B.3.4/B.3.5
  functions, `var`, blocks, bare `let` per shape, strict `let`-identifier
  refusal) and passes alone; 246's suite passes unchanged. `make -j2 test`:
  all 912 suites pass (907 before the merge to `985ac87d`, whose five new
  suites pass with it), with 114/114 cross-origin checks.
- **Unmoved:** `make js-conformance` stays 1154/1158 (its 4 misses are
  `Proxy`, BigInt, and the two symbol-key cases); `make dom-conformance`
  stays 678/678.

## Scoped out

- **`let` as an identifier in a block.** `{ let = 1; }` runs in Node and
  throws here — the same dispatch one level up (a block takes a
  StatementList, whose StatementItems go to the declaration parser first).
  Positive defect, its own phase.
- **Sloppy redeclaration of an async or generator function.** 30 block and
  switch `redeclaration` tests: Phase 747's checker exempts function pairs
  whatever their kind. The mechanism is duplicate-lexical checking, not
  position.
- **Strict legacy octal and numeric separators.** 26 octal + 30 separator
  negative tests — the lexer, not the parser.
- **For-head rules, expression crumbs, the restricted global.** Three
  for-head tests (head/body clash, `for (async of …)` lookahead), the
  arrow-ASI / `?.`-template / `` `\8` `` crumbs, and the runtime `let
  undefined` global collision (GlobalDeclarationInstantiation's
  restricted-global rule) — each its own mechanism, left for its own
  phases.
