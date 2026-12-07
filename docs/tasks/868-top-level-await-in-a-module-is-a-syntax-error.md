# Top-level `await` in a module is a SyntaxError

**Done in Phase 874** ([`docs/phases/874-top-level-await-in-modules.md`](docs/phases/874-top-level-await-in-modules.md),
finding 874 [`docs/findings/874-module-await-is-both-a-grammar-goal-and-a-graph-state.md`](docs/findings/874-module-await-is-both-a-grammar-goal-and-a-graph-state.md)):
added `JsParserContext::is_module` and `Program::has_top_level_await` so `await`
and `for await` parse at module top level (while reserving `await` throughout
module code per ECMA-262 §12.7.2, rejecting `for await` outside async contexts,
and leaving classic scripts untouched), added
`JsInterpreter::instantiate_async_module` so TLA modules hoist functions and
bind live TDZ-checked export getters synchronously during linking and run their
synchronous prefix immediately upon evaluation without an extra async-generator
`yield` microtask, implemented ECMA-262 §16.2.1.5.3 asynchronous cyclic module
graph evaluation in `ModuleGraphEngine` (`EvaluatingAsync`, `cycle_root`,
`pending_async_dependencies`, `async_parent_modules`, `async_eval_order`,
`top_level_capability`, GC-rooted `top_level_promise`), and wired
`ModuleEvalStatus::Pending` through document and worker dynamic `import()`,
`<script type="module">` (uncaught reporting once, delaying `window` `load` and
external script `load`), and module `Worker` startup. Every case below and the
multi-module ordering/cycle/rejection matrix match Node v22.22.3; the CLI repro
prints `got 10`. Oracle: `tests/suites/874-top-level-await-in-modules.cpp` (in
the 855/855 full engine suite, 114/114 cross-origin suite, and 1154/1158 JS
conformance corpus).

Originally reported as still open on 6 December 2026 on `main` at `dc6fe91`,
each line the whole of a module loaded by `<script type="module" src>`, against
Node v22.22.3:

| the module | Node | here |
| :--- | :--- | :--- |
| `const v = await Promise.resolve(5); console.log('got ' + v);` | `got 5` | `SyntaxError: Unexpected identifier 'Promise'` |
| `const m = await import('./lib.mjs'); console.log('got ' + m.x);` | `got 10` | `SyntaxError: Unexpected token 'import'` |
| `console.log('got ' + (await import('./lib.mjs')).x);` | `got 10` | `SyntaxError: Expected ')' after expression.` |
| `const m = await (import('./lib.mjs')); …` | `got 10` | `ReferenceError: await is not defined` |
| `async function f() { const m = await import('./lib.mjs'); … } f();` | `got 10` | `got 10` |
| `import('./lib.mjs').then(…)`, as a statement, an argument, a `return`, an arrow's body | `got 10` | `got 10` |

The last error says how it is read: `await` at the top level is an
identifier.

How it was seen:

```
mkdir /tmp/tla && cd /tmp/tla && printf 'export const x = 10;\n' > lib.mjs
printf "const m = await import('./lib.mjs'); console.log('got ' + m.x);\n" > t.mjs
printf '<!doctype html><script type="module" src="t.mjs"></script>' > t.html && : > e.js
build/litebird --run-script e.js t.html      # Uncaught SyntaxError: Unexpected token 'import' (line 1); node t.mjs: got 10
```

## Files

`src/js/` (the parser: `await` as a keyword at the top level of a module's
body, and nowhere else outside an `async` function; the module record: an
asynchronous evaluation, with importers that wait, ECMA-262 §16.2.1.5.3), a
suite of its own with a module that awaits and one that imports it.

## Described in

ECMA-262 §16.2 (modules, `[[HasTLA]]`, `ExecuteAsyncModule`); the row
"General ES-module semantics and transferable messaging remain open", which
does not name it.
