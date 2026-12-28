# `CSSStyleDeclaration` takes the list iterator, so spread and `for…of` list its properties

**Phase 1159, finding 1159.** A `CSSStyleDeclaration` has an indexed getter and a `length`, but no
`@@iterator`, so `[...element.style]` and `for (… of element.style)` threw a `TypeError` in this engine.
Chromium 158 and jsdom 31.0.0 both give it `Array.prototype.values` as its `@@iterator`, the same function
object the lists use, and list the declared property names. The task is
`docs/tasks/1159-a-cssstyledeclaration-is-not-iterable.md`, and the origin is in the finding
(`5b2657c5`).

**The rule.** WebIDL, "define the iteration methods": an interface with an indexed property getter and a
`length` takes `%Array.prototype.values%` as its `@@iterator`. `DomCollectionBindings.cpp` already applies it
to `NodeList` and `HTMLCollection`. The phase applies the same rule to `CSSStyleDeclaration`, and nothing else.

**The change.** `setup_style_declaration` in `src/js/DomStyleBindings.cpp` defines `kIteratorKey` on the
interface prototype as the `values` function of `Array.prototype`, which the lists use. The declaration's
own properties and its getters and setters are unchanged, and `Object.prototype.hasOwnProperty` says the
iterator is not an own property of the declaration, as in both references.

**Checks.** The suite `tests/suites/1159-a-cssstyledeclaration-is-iterable.cpp` covers the empty spread,
spread after `color` and `margin`, `Array.from`, `for…of` (count and names), the `typeof` and identity
of the iterator, the first `next`, and that indexed reads and `length` still work. Its expected values are
the Chromium 158 output of `iter.js` and `more.js`. It passes alone (`make suite`) and under the
sanitizer build (`make -j2 asan-suite SUITE=…`).

**Not changed.** The declaration's string output, `cssText`, property access, the computed declaration, and
every other interface's iterator are unchanged. Task 913 (`docs/tasks/913-the-objects-a-tree-hands-out.md`)
lists `CSSStyleDeclaration` as a collection among its open gaps, and this phase closes the iteration part of
that gap; its other gaps (`toggleAttribute`, `HTMLCollection`'s iteration protocol, `FormData`, `FileList`,
`DOMRectList`) are not touched here and its row is not struck.
