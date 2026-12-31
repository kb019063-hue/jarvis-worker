# Finding 1597: The template object was built fresh, unfrozen, and `new tag`...`` never attached

**A tagged template's object was built fresh on every evaluation, left
unfrozen, and `new tag`...`` parsed as `new tag` with the template a separate
expression** — nine test262 tests in `language/expressions/tagged-template`
failed on those two facts, measured 29 December 2026 at the pinned commit
`2e58f87d8350` (16 of 27 passed; the two other failures are the `tco-*`
proper-tail-call pair).

§13.2.8 GetTemplateObject says the strings array and its `raw` are built
**once per call site per realm**: the realm keeps a cache whose key is the
source location, and the object is a frozen array — indexes
`{enumerable: true, writable: false, configurable: false}`, `length`
`{enumerable: false, writable: false, configurable: false}` — whose `raw` is
its own hidden frozen array (`{writable: false, enumerable: false,
configurable: false}`). The engine built both arrays per evaluation, defined
`raw` hidden but wrote nothing down frozen: `t.test262Prop = true` succeeded
in sloppy code and threw nothing in strict, `t[0] = 'x'` succeeded, and two
evaluations of one site handed the tag two objects. `cache-same-site.js`,
`cache-different-functions-same-site.js`, `cache-same-site-top-level.js`,
`cache-eval-inner-function.js` and `template-object-template-map.js` grade
the cache; `template-object.js` and `template-object-frozen-*` grade the
freeze.

`new tag`...``: a tagged template **is** a MemberExpression
(`MemberExpression : MemberExpression TemplateLiteral`), so `new tag`...``
is `new (tag`...`)` — the tag runs with the template object (the tagged
template's own evaluation, §13.3.2.1), and the `new` constructs **what the
tag returned** with the parenthesized arguments. The engine's `parse_new`
member walk had no template branch, so the template attached *outside* the
`new`: the AST was a tagged template whose tag was `new tag` — constructing
the tag function instead of calling it — and `templateObject` was never
written. `constructor-invocation.js` reads the difference:
`instance instanceof Constructor` is true only because the tag *returned*
`Constructor`, `arg` stays `undefined` because the constructor receives only
the parenthesized arguments, and `templateObject[0]` is `'first template'`
because the tag ran.

The engine's cache is keyed by the AST node of the call site: one script's
loop and two factory closures share their object, and a re-parse of the same
text (a second `eval`) is a new location — `cache-eval-inner-function.js`
asks exactly that and Node v22.22.3 answers it the same way. The bytecode
path asks the same helper (`js_template_object_for`) with a key the compiler
emits from the same node, so `verify-bytecode`'s 1,224-case agreement holds
and both paths hand the tag one object per site.
