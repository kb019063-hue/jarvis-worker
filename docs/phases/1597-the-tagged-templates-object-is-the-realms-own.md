# Phase 1597: The tagged template's object is the realm's own

Finding [1597](../findings/1597-the-template-object-was-built-fresh-and-unfrozen.md).
The engine built a tagged template's object fresh on every evaluation and
left it open, and `new tag`...`` never reached a constructor at all.

## What was wrong

Three things read one paragraph of §13.2.8 (GetTemplateObject) and one
production of the MemberExpression grammar:

- The strings array and its `raw` were built fresh per evaluation, `raw`
  defined hidden but nothing frozen: `templateObject.test262Prop = true` took
  in sloppy code and threw nothing in strict, and two evaluations of one call
  site handed the tag two different objects. `template-object.js`,
  `template-object-frozen-{strict,non-strict}.js`, `template-map` and the
  three `cache-*` files grade this.
- The per-site cache the paragraph asks for — "the realm's template cache is
  for source code locations" — did not exist, so `cache-same-site.js` and its
  three relatives failed.
- `new tag`...`` was parsed as `new tag` with the template a separate
  expression: `parse_new`'s member walk had no template branch, so
  `constructor-invocation.js` failed with `Expected true but got false` — the
  tag never ran, `templateObject` stayed null.

## What changed

- `src/js/JsOps.cpp` (`js_template_object_for`): the frozen strings array
  with its hidden frozen `raw`, built once per call site per realm. The cache
  is `JsIntrinsics::template_cache`, keyed by the call site's AST node — one
  script's loop shares its object, two factory closures share theirs (same
  location, same script), and a re-parse of the same text is a *new*
  location, which is what `cache-eval-inner-function` grades. The map's
  values are rooted with the realm's other intrinsics. Each array's indexes
  go through the descriptor path (`define_array_index_descriptor`), because a
  dense slot carries no attribute bits — the map entry is where
  `{writable: false, configurable: false}` lives, and the define marks the
  dense slot a hole so reads consult it.
- `src/js/JsEval.cpp`: `eval_tagged_template` asks the cache instead of
  building the arrays.
- `src/js/JsParser.cpp`: `parse_new`'s member walk extends with a template
  (`MemberExpression : MemberExpression TemplateLiteral`), so `new tag`...``
  is `new (tag`...`)` — the tagged template is the MemberExpression the
  `new` names; evaluating it is the tag's own call with the template object
  (§13.3.2.1), and the `new` constructs what the tag returned with the
  parenthesized arguments and nothing else. That reading is what
  `constructor-invocation.js` grades: `arg` stays `undefined` and
  `instance instanceof Constructor` is true because the tag *returned*
  `Constructor`.
- The bytecode path: `OpDefineTemplateRaw` becomes `OpTemplateObject`, which
  asks the same helper with the site key the compiler emits from the same AST
  node, so both paths hand the tag one object per site; `new` over a tagged
  template compiles as it parses (the callee's tag call, then
  `OpConstruct` of its result).

## Verification

```
$ python3 tools/conformance/run_test262.py --binary before=/tmp/lb-before-1597 --binary now=build/litebird language/expressions/tagged-template
  9 pass in now and not in before; 0 pass in before and not in now
$ python3 tools/conformance/run_test262.py --binary now=build/litebird language/expressions/tagged-template
  25 pass (92.6%) [fail 2]      # the two left are the tco- proper-tail-call pair
$ make verify-bytecode
  1224/1224 agree; 6/6 still refused, 0 no longer refused
```

The graded default directories are **15,667 on both binaries, nothing moved**
(`built-ins/Object` … `language/expressions/property-accessors`),
`make test` passes whole, js-conformance 1,202/1,203, dom-conformance 678/678.
`tests/suites/1597-the-tagged-templates-object.cpp` pins the cache (same site,
different site, two closures, the top-level loop, the re-parsed eval), the
descriptors of `raw`, an index and `length`, the silent and strict refusals,
and the `new tag`...`` shape (the tag runs, the constructor gets only the
parenthesized arguments, one `new` site one object).

## Still open

The two `tco-*` failures are proper tail calls — the standard leads there
against Node v22.22.3 and Chromium 158 alike, and that is a phase of its own
shape, not this defect. The template cache is keyed by the AST node and so
lives as long as the realm does; a script that evals thousands of distinct
texts grows it by one small array per site, which is the same order V8's
script-bound cache grows in.
