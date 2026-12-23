# The objects a tree hands out, by three implementations

**The objects a tree hands out** since Phase 913 ([phase](docs/phases/913-the-objects-a-tree-hands-out.md), [finding](docs/findings/913-what-the-objects-a-tree-hands-out-agree-on.md)): the differentials before this one asked an element or an interface — a declaration's computed value (806), a `CSSStyleDeclaration` written by a script (814), a `style` attribute's text (847), a stylesheet's rules (853), a `Range` (859), the walkers (881), a `Selection` (894). This asks the objects a DOM hands out in an element's place: `classList` and `relList` (`DOMTokenList`), `attributes` (`NamedNodeMap`, whose items are `Attr` nodes), `dataset` (`DOMStringMap`, mirroring `data-*` both ways), and the collections a query returns, live (`children`, `childNodes`, `getElementsByClassName`) or static (`querySelectorAll`). 200 pages of ten hosts, a tree and a link, ten to fourteen questions each from 41.

A probe found jsdom 31.0.0 and Chromium 158.0.0 agreeing on 25 of 27 questions and 20 of 21 harder ones; the disagreements are two shapes the lane excludes (the identity of a `getElementsByTagName` result, the source text of a native method). The run is **4,412 answers graded, 0 excluded, 0 disagreements**: the second lane in a row with nothing to fix, and the ledger is empty on purpose — a floor that keeps `classList`, the attribute map, `dataset` and a collection's liveness at the answers two other implementations give.

**Measured further in Phase 1241** ([phase](../phases/1241-collections-toggle-attribute.md),
[finding](../findings/1241-toggle-attribute-agrees.md)): ten read questions and four validation-error
questions now ask `toggleAttribute` on fresh detached elements after each seeded programme. The
return value and attribute value, forced and unforced calls, force/name conversion, HTML and SVG
attribute-name case, and previously held `attributes`, `dataset` and `classList` objects agree in
all three implementations. The original 4,412 answers are preserved; the expanded lane grades
**7,212 answers, 0 excluded, 0 disagreements**. A second mutation control forces one toggle to be a
no-op on the engine's page only: all 200 changed answers are reported. No engine fix was needed.

**Measured further in Phase 1245** ([phase](../phases/1245-live-htmlcollection-iteration.md),
[finding](../findings/1245-htmlcollection-iterators-stay-live.md)): seventeen fixed questions now
ask `HTMLCollection`'s iteration protocol on detached trees. They check array-iterator identity,
indexed order rather than named/expando properties, iterator results, appends/removals/replacement
and insertion across a cursor, refilling a cleared tree, independent cursors, permanent exhaustion,
class/tag membership changes, `for...of` resumption and `Array.from` during an append. The original
7,212 answers stay unchanged; the expanded lane grades **10,612 answers, 0 excluded,
0 disagreements**. A third mutation control snapshots one collection before an append on the
engine's page only; all 200 changed answers are reported. No engine fix was needed.

**Measured further in Phase 1256** ([phase](../phases/1256-a-rule-keeps-its-style-collection.md),
[finding](../findings/1256-style-collections-and-a-rules-same-object.md)): seventeen questions now
ask `CSSStyleDeclaration` as an indexed collection, on fresh elements and a simple style rule.
They check `length`/`item`/indices, index enumeration and order across writes/removals, held style
objects after attribute replacement, custom-property name case, iterator identity/liveness and
completion. The probe found `CSSStyleRule.style` returning a different object on each read;
its getter now caches the object on its owning rule, as CSSOM's `[SameObject]` requires. The
expanded lane grades **14,012 answers, 0 excluded, 0 disagreements**, preserving all earlier
10,612 answers; its base-engine run differs on the rule identity question on all 200 pages.
Twenty self-controls and four mutation controls pass. Duplicate declaration parsing order was
found separately and remains [an open task](1256-duplicate-declarations-keep-their-first-index.md).

**Still open:** `FormData`/`FileList`/`DOMRectList` remain lane gaps, and the duplicate parse-order
case is tracked separately. This CSSStyleDeclaration coverage is for simple inline longhands and
a style rule, not computed-style property inventories, shorthand expansion, all rule subclasses,
cross-realm calls or reaction timing. The parent task stays open.

## Files

`src/js/DomStyleBindings.cpp`, `tools/computed/collection_objects.py`, `tools/computed/diff_collections.py`, `tests/computed/collections-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §7.1 (`DOMTokenList`), §4.9 (`NamedNodeMap` and `Attr`), §7.3 (`DOMStringMap`), §4.2.10 (`HTMLCollection`), §4.2.11 (`NodeList`), `docs/phases/913-the-objects-a-tree-hands-out.md`

## Note

`make diff-collections` is the lane against its (empty) ledger; `python3 tools/computed/diff_collections.py --verbose` prints every graded answer with the question that produced it. The corpus is 200 cases at seed 1, with fourteen fixed `toggleAttribute`, seventeen fixed `HTMLCollection` iteration and seventeen fixed `CSSStyleDeclaration` follow-ups per case on fresh detached elements/trees (plus one short-lived sheet) after the seeded questions. `grading.vacuous()` fails the run on a non-error question that throws in all three implementations. `--self-test` checks that the original seeded programmes, fixtures and mutation scopes stay unchanged; `--mutation` runs the token, toggle, HTML iterator and style iterator controls.
