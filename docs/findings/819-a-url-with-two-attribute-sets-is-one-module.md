# Attributes ride all the way to the fetch; one URL still means one module.

# The mechanism

Import attributes are three small machines that had to agree:

1. **The clause is grammar, evaluated nowhere.** The static `with { ... }`
   clause is parsed by `parse_module_attribute_clause` (`src/js/Worker.cpp`)
   into `ModuleDependency.attributes` — ordered pairs, IdentifierName or
   string keys, string values, no duplicates, trailing comma and `{}` allowed.
   The check runs after `module_statement_end` but *before* its newline-ASI
   rule, which is what lets `from './b.js'\nwith {}` parse (Node does).
   Dynamic `import()`'s second argument is different in kind: it is an
   expression (`ImportCallExpr.options`), evaluated by `eval_import_call`,
   whose `with` object is enumerated at run time. Node's three TypeErrors —
   non-object second argument, non-object `with`, non-string value — are
   reproduced as *rejected promises*, never synchronous throws, and unknown
   option keys are ignored.

2. **The pairs ride to the fetch.** `DynamicImportHandler` and
   `ScriptModuleGraph::import_resolved` take an `ImportAttributes` parameter
   (the type lives in `JsOps.hpp` because `Worker.hpp` only forward-declares
   `JsInterpreter`), the worker and document handlers capture it **by value**
   into their posted jobs, and `discover_external` hands it to
   `load_worker_script`, whose `ModuleScriptKind` selects the MIME policy.
   Validation happens *after* the fetch, in Node's order: unsupported key →
   unsupported `type` value → `is not of type "json"` →
   `needs an import attribute of "type: json"`. Each failure is recorded as a
   `ParseFailed` entry with a TypeError `error_value`, so a static edge and a
   dynamic `import()` that fail the same way report the same message.

3. **JSON is parsed twice on purpose.** A `type: "json"` record is validated
   with `Json::parse` at discover time (bad content → SyntaxError naming the
   module, e.g. `https://…/bad.json: Unexpected character in JSON: …`) and
   rewritten to `export default JSON.parse(<quoted source>);`. The second
   parse at evaluation time is what keeps `__proto__` an **own key** with the
   prototype chain untouched — Node's own probe
   (`ownKeys=["__proto__"]`, `getPrototypeOf===Object.prototype`,
   no leak onto `Object.prototype`) — where an object-literal embed would run
   the `__proto__` setter. The module-worker suite pins exactly that.

# Node v22.22.3 correspondence

| Form | Node | engine before | engine after |
| --- | --- | --- | --- |
| `import x from './a.json' with { type: 'json' }` | accepted | SyntaxError ("expected ';', got with") | accepted, pinned |
| `import * as ns from … with { type: 'json' }` | accepted (`ns` keys = `['default']`) | SyntaxError | accepted, pinned |
| `with { type: 'json', }` (trailing comma) | accepted | n/a | accepted, pinned |
| `with { "type": "json" }` (string key) | accepted | n/a | accepted, pinned |
| `with {}` on a JS module | accepted | n/a | accepted, pinned |
| `from './b.js'\nwith {}` (newline before `with`) | accepted | n/a | accepted, pinned |
| `export { default as v } from './a.json' with { type: 'json' }` | accepted | SyntaxError | accepted, pinned |
| `import(x, { with: { type: 'json' } })` | accepted | **SyntaxError** ("import() takes one argument") | accepted, pinned |
| `import(x,)` / `import(x, {})` (trailing comma) | accepted | SyntaxError | accepted, pinned |
| `import(x, 5)` | **rejects** (promise): `The second argument to import() must be an object` | n/a (parse beat it) | rejected promise, pinned |
| `import(x, { with: 5 })` | rejects: `The 'assert' option must be an object` | n/a | rejected promise, pinned |
| `import(x, { with: { type: 5 } })` | rejects: `Import assertion value must be a string` | n/a | rejected promise, pinned |
| `import(x, { other: 1 })` (unknown option key) | ignored, import proceeds | n/a | ignored, pinned |
| `.json` without attributes | TypeError: `Module "…" needs an import attribute of "type: json"` | never fetched | same message, pinned |
| `type: 'json'` on a JS MIME | TypeError: `Module "…" is not of type "json"` | never fetched | same message, pinned |
| `with { foo: 'bar' }` | TypeError: `Import attribute "foo" with value "bar" is not supported in …` | n/a | same message, pinned |
| `with { type: 'javascript' }` | TypeError: `Import attribute "type" with value "javascript" is not supported in …` | n/a | same message, pinned |
| `with { type: 5 }` | SyntaxError | SyntaxError (different wording) | SyntaxError, pinned |
| `with { ['type']: 'json' }` (computed key) | SyntaxError | SyntaxError (different wording) | SyntaxError, pinned |
| `with { type: 'json', type: 'json' }` (duplicate) | SyntaxError | n/a | SyntaxError, pinned |
| bad JSON content under `type: 'json'` | SyntaxError naming the URL | n/a | SyntaxError naming the URL, pinned |
| `{"__proto__": …}` JSON module | own key, chain intact, no leak | n/a | pinned |

All 23 test262 gains live in
`language/expressions/dynamic-import/import-attributes/` (the whole directory
moves from "import() takes one argument" SyntaxErrors to real evaluation);
`verify-bytecode` shows the widened `import()` parse changes no stored
bytecode (48/48 still refused, 0 agreement failures).

# Why it is not more

The module map is still keyed by URL alone. Node keys a module by
(url, attributes): `import x from './a.json'` and
`import y from './a.json' with { type: 'json' }` can coexist there (the first
errors at fetch, the second succeeds); here one record serves both edges, so
the bad edge fails the good one too — recorded as this phase's boundary. The
same one-key property means a dynamic `import()` that fails attribute
validation first caches a `ParseFailed` record that a later well-formed edge
of the same URL inherits. Import maps, top-level `await`, and cross-agent
transferable ports remain other rows' work.
