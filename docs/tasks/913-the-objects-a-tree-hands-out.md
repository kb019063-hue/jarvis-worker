# The objects a tree hands out, by three implementations

**The objects a tree hands out** since Phase 913 ([phase](docs/phases/913-the-objects-a-tree-hands-out.md), [finding](docs/findings/913-what-the-objects-a-tree-hands-out-agree-on.md)): the differentials before this one asked an element or an interface — a declaration's computed value (806), a `CSSStyleDeclaration` written by a script (814), a `style` attribute's text (847), a stylesheet's rules (853), a `Range` (859), the walkers (881), a `Selection` (894). This asks the objects a DOM hands out in an element's place: `classList` and `relList` (`DOMTokenList`), `attributes` (`NamedNodeMap`, whose items are `Attr` nodes), `dataset` (`DOMStringMap`, mirroring `data-*` both ways), and the collections a query returns, live (`children`, `childNodes`, `getElementsByClassName`) or static (`querySelectorAll`). 200 pages of ten hosts, a tree and a link, ten to fourteen questions each from 41.

A probe found jsdom 31.0.0 and Chromium 158.0.0 agreeing on 25 of 27 questions and 20 of 21 harder ones; the disagreements are two shapes the lane excludes (the identity of a `getElementsByTagName` result, the source text of a native method). The run is **4,412 answers graded, 0 excluded, 0 disagreements**: the second lane in a row with nothing to fix, and the ledger is empty on purpose — a floor that keeps `classList`, the attribute map, `dataset` and a collection's liveness at the answers two other implementations give.

**Still open:** nothing in the engine. The lane's own gaps are `toggleAttribute`, `HTMLCollection`'s iteration protocol, `CSSStyleDeclaration` as a collection (asked by 814 and 853 from their side), and `FormData`/`FileList`/`DOMRectList`.

## Files

`tools/computed/collection_objects.py`, `tools/computed/diff_collections.py`, `tests/computed/collections-ledger.txt`, `Makefile`, `.github/workflows/ci.yml`

## Described in

DOM §7.1 (`DOMTokenList`), §4.9 (`NamedNodeMap` and `Attr`), §7.3 (`DOMStringMap`), §4.2.10 (`HTMLCollection`), §4.2.11 (`NodeList`), `docs/phases/913-the-objects-a-tree-hands-out.md`

## Note

`make diff-collections` is the lane against its (empty) ledger; `python3 tools/computed/diff_collections.py --verbose` prints every graded answer with the question that produced it. The corpus is 200 cases at seed 1, every question owns a host of its own so order never carries meaning, and `grading.vacuous()` fails the run on a question that is the same exception in all three implementations.
