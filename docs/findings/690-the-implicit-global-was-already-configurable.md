# Finding 690 — the implicit global was already configurable

**Severity:** none in the engine. The row that recorded the defect described a
state that had already changed: row 36's "Still open" clause said a sloppy
implicit global (`zz = 3`) reported `configurable: false`. It did not.

**Found by:** reading row 36 after row 73 turned out to be claimed by #689.
Row 36 named `src/js/JsEval.cpp:2439` and PR #421 as the blockers. #421 is not
an open pull request any more; its work is in `main`.

**Evidence on `main`:**

- `tests/suites/431-global-configurable.cpp` asserts, for `zzImplicit = 3`,
  `writable,enumerable,configurable` = `true,true,true` and that
  `delete globalThis.zzImplicit` is `true`. The suite's own comment says #421
  landed and the case is closed.
- Probed in this phase on the engine and in Node v22.22.3 with the same
  statements:

| statement | Node | engine |
|---|---|---|
| `zz = 3` at top level, then the descriptor | `configurable=true writable=true enumerable=true` | same |
| `yy = 4` inside a function, then the descriptor | same | same |
| `globalThis.ww = 5`, then the descriptor | same | same |
| `delete globalThis.yy` after the implicit assignment | `true` | `true` |
| `var q` at top level, then the descriptor | `configurable=false` | `configurable=false` |

**What this does not change:** the rule the row states is unchanged. A `var`
and a function declared by a script stay non-configurable (§9.1.1.4). An
implicit global is `{writable: true, enumerable: true, configurable: true}`.

**Correction:** the row's text is now marked closed, and the open clause is
removed. No engine code changed.
