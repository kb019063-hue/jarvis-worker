# A string module name and every name a binding pattern binds are exported names.

# The mechanism

The transformer in `src/js/Worker.cpp` builds a module's export table and namespace from tokens; two static-subset refusals stood between it and the grammar:

1. **`module_export_name_token` accepted IdentifierName only**, with a comment deferring "string-named imports/exports to a future complete module grammar". The grammar's `ModuleExportName` is IdentifierName *or* StringLiteral, and `JsLexer::scan_string` already produces the cooked value (quotes stripped, escapes decoded) — so the token text is the exact property key `namespace["raw name"]` looks up. The widening is confined: every position where a string is not a ModuleExportName re-checks it as a binding identifier right after (`module_binding_token`), which is what keeps `import { "s" }` (no `as`) and `export { "s" };` (no `from`) — both SyntaxErrors in Node v22.22.3 — SyntaxErrors here, with the engine's own wording.
2. **`collect_simple_exported_declarations` refused binding patterns** ("require simple identifier bindings"), so `export const { a } = o` threw `SyntaxError: Unsupported ES module worker syntax` before evaluation — while the parser had *already* parsed it (the refusal was in the transformer's name-collection pass). The new `collect_binding_pattern_exports` walk mirrors what `JsParser.cpp` records into `lexical_decls` through `collect_names`: identifiers at binding positions are exported, property keys (string/number/computed/`identifier:`) and elisions are not, `=` defaults are skipped by depth (an AssignmentExpression has no top-level comma, so depth alone finds the element end), `...rest` binds its target, and nested patterns recurse. The parser stays the authority: a malformed pattern still fails `parse_module_source` before the walk matters.
3. **Multi-declarator `export let a, b = 5` never was broken** — the collector's comma re-arms the binding position — and is now pinned (Phase 804's suite reads `mb` through the namespace after `ma = 2`).

# Node v22.22.3 correspondence

The engine's accepts and refusals were differential-tested against Node v22.22.3 before the fix and after:

| Form | Node | engine before | engine after |
| --- | --- | --- | --- |
| `export let a, b = 5` | accepted | accepted (unpinned) | accepted, pinned |
| `export const { p, q } = {p:1,q:2}` | accepted | **SyntaxError** ("require simple identifier bindings") | accepted |
| `export const [x, , y=5, ...t] = …` | accepted | **SyntaxError** | accepted |
| `export { v as "str name" }` | accepted | **SyntaxError** ("expected exported name after as") | accepted |
| `import { "str name" as s } from` | accepted | **SyntaxError** ("expected imported name inside import list") | accepted |
| `export { "raw" as a } from` | accepted | **SyntaxError** ("expected local name inside export list") | accepted |
| `export { "raw" } from` | accepted | accepted | accepted, pinned |
| `export * as "ns name" from` | accepted | accepted | accepted, pinned |
| `import { "s" } from` (shorthand) | **SyntaxError** | SyntaxError | SyntaxError (pinned) |
| `export { "s" };` (no `as`) | **SyntaxError** | SyntaxError | SyntaxError (pinned) |
| `export { a as "d", b as "d" }` (duplicate) | **SyntaxError** ("Duplicate export of 'd'") | n/a (parse beat it) | SyntaxError ("duplicate export 'd'") |

`export *` propagates string names in Node (`export * from` a module exporting `"starred"` → `m["starred"]`); this engine's star chain includes them in `export_names`, and Phase 804's suite pins it through `chain3.js`.

# Why it is not more

The walker exports *names*; it never interprets values (the parser evaluates the declaration), and it never guesses: a token that is neither a key, a pattern, nor a binding identifier ends the walk at `tokens.size()`, leaving the real parser to fail the source. The three refusals that remain are the grammar's, not the subset's: string shorthand imports, string local exports without `from`, and duplicate export names (caught earlier than Node's — at transform time rather than instantiation — with the same SyntaxError class).
