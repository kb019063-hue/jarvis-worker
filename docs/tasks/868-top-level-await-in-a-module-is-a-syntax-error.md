# Top-level `await` in a module is a SyntaxError

**Still open.** A module may `await` at its top level since ES2022: the
module's evaluation is then asynchronous, and the modules that import it
wait for it. Here `await` at the top level of a module is not parsed, so
the whole module fails, and with it every module that imports it. `await`
inside an `async` function is right, and so is a dynamic `import()` in every
place it was put but after a top-level `await`. Measured on 6 December 2026
by the landing session on `main` at `dc6fe91`, each line the whole of a
module loaded by `<script type="module" src>`, against Node v22.22.3:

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
