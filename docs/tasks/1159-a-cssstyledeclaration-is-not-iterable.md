# `[...element.style]` throws: a `CSSStyleDeclaration` has no `@@iterator`

**A `CSSStyleDeclaration` is not iterable** (Phase 1159, finding 1159). Chromium 158 and jsdom 31.0.0 both
give the declaration the `@@iterator` of an indexed list: `CSSStyleDeclaration.prototype[Symbol.iterator]`
is `Array.prototype.values`, the same function object (WebIDL, "define the iteration methods", for an
interface with an indexed property getter and a `length`). So `[...element.style]`, `for (var p of
element.style)` and `Array.from(element.style)` list the property names in both references. In this
engine `Array.from` works, because it reads the array-like shape, but spread and `for…of` throw
`TypeError: … is not iterable`. The declaration has the indexed getter and `length` already
(`element.style[0]`, `element.style.length`), so the only thing missing is the iterator.

Found while checking the "still open" line of the objects a tree hands out (Phase 913,
`docs/tasks/913-the-objects-a-tree-hands-out.md`), which names `CSSStyleDeclaration` as a collection that
its lane does not grade.

## Files

`src/js/DomStyleBindings.cpp` (the `CSSStyleDeclaration` interface, `setup_style_declaration`).

## Described in

WebIDL, "define the iteration methods" (an interface with an indexed property getter takes
%Array.prototype.values% as its @@iterator); CSSOM (the `CSSStyleDeclaration` interface);
`src/js/DomCollectionBindings.cpp` (the same rule for `NodeList` and `HTMLCollection`, `define_list_iteration`).

## Note

Measured on Chromium 158 and jsdom 31.0.0 against the engine, with one probe that the suite of this
phase repeats: `typeof d.style[Symbol.iterator]` is `function` in both references and in the
engine it is `undefined`; `[...d.style]` is the list of the declared property names in both references and
a `TypeError` in the engine.
