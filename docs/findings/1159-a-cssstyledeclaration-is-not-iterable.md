# `[...element.style]` throws because `CSSStyleDeclaration` has no `@@iterator`

**Finding 1159.** Measured on Chromium 158 with `tools/watch/chrome.sh`, on jsdom 31.0.0, and on this
engine with `build/litebird --run-script`. The probes are in `.scratch-1159/` (`iter.js`, `more.js`); the
suite is `tests/suites/1159-a-cssstyledeclaration-is-iterable.cpp`. The phase doc has the rule.

**What was missing.** `setup_style_declaration` in `src/js/DomStyleBindings.cpp` gave the declaration its
indexed getter and `length`, but no `Symbol.iterator`. `typeof element.style[Symbol.iterator]` was
`undefined`, so `[...element.style]` and `for (… of element.style)` threw
`TypeError: … is not iterable`. `Array.from` worked, because it reads the array-like shape and needs no
iterator. The two references disagree with the engine here, and agree with each other: both have
`CSSStyleDeclaration.prototype[Symbol.iterator] === Array.prototype.values`.

**Where it came from.** `git log -S` over `origin/main`, restricted to `src/js/DomStyleBindings.cpp`,
finds `setup_style_declaration` first in `5b2657c5` ("DOM bindings: CSSStyleDeclaration …; not linked
yet [skip ci]", 13 November 2026), and no commit since adds `kIteratorKey` to that file. The commit
that gave the lists their iterator, `5c319ff4`, does not reach the style declaration: the lists take
their iterator through `define_list_iteration` in `src/js/DomCollectionBindings.cpp`, and the
declaration never did. So the origin is `5b2657c5`, where the declaration was added without the rule
that the lists already follow.

**Why it was not already known.** Task 913 (`docs/tasks/913-the-objects-a-tree-hands-out.md`) names
`CSSStyleDeclaration` as a collection among its open gaps, and tasks 814 and 853 ask for the same thing from
their side. Their lanes did not grade iteration, so the gap stayed open.

**Fix.** Give the declaration the same `@@iterator` as the lists: `Array.prototype.values`, the very same
function object, defined as a hidden property of the interface prototype. Nothing else changes.

**Measured after the fix.** The probe `iter.js` gives the same output as Chromium 158: `typeof` is
`function`, the iterator is `Array.values` (true), the spread and `for…of` and `Array.from` all give
`["color","margin-top","margin-right","margin-bottom","margin-left"]`. `more.js` (empty spread `[]`,
for-of count 5, `Object.prototype.hasOwnProperty.call(d.style, Symbol.iterator)` false, first `next`
`{"value":"color","done":false}`) is identical to Chromium too. jsdom 31 agrees on all of these.
